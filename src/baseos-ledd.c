/*
 * baseos-ledd -- Native Pocket AIS (RK3562) joystick RGB LED daemon & client.
 *
 * Speaks the Pocket AIS UART1 (/dev/ttyS1, 9600 8N1) 1-byte MCU protocol
 * directly with zero dependency on stock eMMC binaries, and exposes a
 * low-latency Unix datagram socket (/run/baseos-led.sock) for frontends to
 * drive static modes, RGB frames, and music-reactive lighting.
 *
 * Protocol (reverse-engineered from stock Pocket AIS mcu_led):
 *   UART:   /dev/ttyS1, 9600 8N1, write-only
 *   Power:  /sys/kernel/debug/regulator/vcc-led/enable (0/1)
 *   Init:   0x20=4, 0x21=8, 0x22=12 (Pocket AIS), 0x23=16 LEDs
 *   Modes:  1=G, 2=B, 3=R, 4=Cyan, 5=Yellow, 6=Magenta, 7=White,
 *           8=Rainbow scroll, 9=Off, 17..23=Breath color, 24=Breath rainbow
 *   Bri:    byte = 51 - level, hardware levels 1..4 (0x32..0x2F)
 *
 * Usage:
 *   baseos-ledd --daemon                  Run background socket daemon
 *   baseos-ledd --send "<cmd>"            Send command to daemon (or direct fallback)
 *   baseos-ledd --direct "<cmd>"          Execute command directly on UART1
 */

#define _GNU_SOURCE
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define UART_DEV_DEFAULT "/dev/ttyS1"
#define VCC_LED_PATH     "/sys/kernel/debug/regulator/vcc-led/enable"
#define SOCK_PATH        "/run/baseos-led.sock"
#define CFG_PATH         "/data/led.conf"

#define CMD_INIT_12      0x22
#define MODE_OFF         9
#define DEFAULT_MODE_STR "LED_G_B"
#define DEFAULT_MODE_ID  4
#define DEFAULT_BRI      3

static volatile sig_atomic_t g_quit = 0;

static void on_signal(int sig) {
	(void)sig;
	g_quit = 1;
}

static uint64_t now_ms(void) {
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (uint64_t)ts.tv_sec * 1000ULL + (uint64_t)(ts.tv_nsec / 1000000L);
}

static int clamp_int(int v, int lo, int hi) {
	if (v < lo) return lo;
	if (v > hi) return hi;
	return v;
}

/* Normalize brightness: 0=off, 1..4=hardware levels, 5..255=legacy scale -> 1..4 */
static int normalize_bri(int raw) {
	if (raw <= 0) return 0;
	if (raw <= 4) return raw;
	if (raw > 255) raw = 255;
	return 1 + ((raw - 1) * 3) / 254;
}

static int parse_mode_name(const char *s) {
	if (!s || !*s) return -1;

	/* Numeric ID directly? */
	char *end = NULL;
	long num = strtol(s, &end, 10);
	if (end && *end == '\0') {
		if ((num >= 1 && num <= 9) || (num >= 17 && num <= 24))
			return (int)num;
		return -1;
	}

	if (!strcasecmp(s, "LED_G") || !strcasecmp(s, "green") || !strcasecmp(s, "g")) return 1;
	if (!strcasecmp(s, "LED_B") || !strcasecmp(s, "blue") || !strcasecmp(s, "b")) return 2;
	if (!strcasecmp(s, "LED_R") || !strcasecmp(s, "red") || !strcasecmp(s, "r")) return 3;
	if (!strcasecmp(s, "LED_G_B") || !strcasecmp(s, "cyan") || !strcasecmp(s, "c")) return 4;
	if (!strcasecmp(s, "LED_R_G") || !strcasecmp(s, "yellow") || !strcasecmp(s, "y")) return 5;
	if (!strcasecmp(s, "LED_B_R") || !strcasecmp(s, "magenta") || !strcasecmp(s, "purple") || !strcasecmp(s, "m")) return 6;
	if (!strcasecmp(s, "LED_R_B_G") || !strcasecmp(s, "white") || !strcasecmp(s, "w")) return 7;
	if (!strcasecmp(s, "LED_SCROLLING") || !strcasecmp(s, "rainbow") || !strcasecmp(s, "scroll")) return 8;
	if (!strcasecmp(s, "LED_OFF") || !strcasecmp(s, "off")) return 9;
	if (!strcasecmp(s, "LED_BREATH_G") || !strcasecmp(s, "breath_g")) return 17;
	if (!strcasecmp(s, "LED_BREATH_B") || !strcasecmp(s, "breath_b")) return 18;
	if (!strcasecmp(s, "LED_BREATH_R") || !strcasecmp(s, "breath_r")) return 19;
	if (!strcasecmp(s, "LED_BREATH_G_B") || !strcasecmp(s, "breath_c")) return 20;
	if (!strcasecmp(s, "LED_BREATH_R_G") || !strcasecmp(s, "breath_y")) return 21;
	if (!strcasecmp(s, "LED_BREATH_B_R") || !strcasecmp(s, "breath_m")) return 22;
	if (!strcasecmp(s, "LED_BREATH_R_B_G") || !strcasecmp(s, "breath_w")) return 23;
	if (!strcasecmp(s, "LED_BREATH") || !strcasecmp(s, "breath")) return 24;
	return -1;
}

typedef struct {
	int uart_fd;
	int powered;
	int inited;
	int cur_mode;
	int cur_bri;

	/* Saved persistent config */
	int cfg_mode;
	int cfg_bri;

	/* Music-reactive envelope state */
	bool audio_active;
	double env;
	double prev_env;
	int beat_palette_idx;
	uint64_t last_beat_ms;
	uint64_t last_audio_ms;
	uint64_t last_stream_tx_ms;
} led_ctx_t;

static int vcc_read(void) {
	int fd = open(VCC_LED_PATH, O_RDONLY);
	if (fd < 0) return -1;
	char buf[8] = {0};
	ssize_t n = read(fd, buf, sizeof(buf) - 1);
	close(fd);
	if (n <= 0) return -1;
	return (buf[0] == '1') ? 1 : 0;
}

static void vcc_write(int on) {
	int fd = open(VCC_LED_PATH, O_WRONLY);
	if (fd < 0) return;
	const char *val = on ? "1\n" : "0\n";
	ssize_t r = write(fd, val, 2);
	(void)r;
	close(fd);
}

static int uart_open_dev(const char *path) {
	int fd = open(path, O_WRONLY | O_NOCTTY | O_NONBLOCK);
	if (fd < 0) return -1;

	struct termios tio;
	if (tcgetattr(fd, &tio) == 0) {
		cfsetospeed(&tio, B9600);
		cfsetispeed(&tio, B9600);
		tio.c_cflag &= ~(PARENB | CSTOPB | CSIZE);
		tio.c_cflag |= (CS8 | CLOCAL);
		tio.c_oflag &= ~OPOST;
		tcsetattr(fd, TCSANOW, &tio);
	}
	return fd;
}

static int uart_send_byte(led_ctx_t *ctx, uint8_t b, int repeat) {
	if (ctx->uart_fd < 0) {
		ctx->uart_fd = uart_open_dev(UART_DEV_DEFAULT);
		if (ctx->uart_fd < 0) return -1;
	}
	if (repeat < 1) repeat = 1;
	for (int i = 0; i < repeat; i++) {
		ssize_t n = write(ctx->uart_fd, &b, 1);
		if (n < 0 && (errno == EBADF || errno == EIO)) {
			close(ctx->uart_fd);
			ctx->uart_fd = uart_open_dev(UART_DEV_DEFAULT);
			if (ctx->uart_fd < 0) return -1;
			n = write(ctx->uart_fd, &b, 1);
		}
		if (n < 0) return -1;
		if (repeat > 1) usleep(3000);
	}
	return 0;
}

static void led_ensure_powered(led_ctx_t *ctx) {
	if (ctx->powered != 1) {
		int hw = vcc_read();
		if (hw != 1) {
			vcc_write(1);
			usleep(25000); /* 25 ms MCU power-up settle */
			ctx->inited = 0;
		}
		ctx->powered = 1;
	}
	if (!ctx->inited) {
		uart_send_byte(ctx, CMD_INIT_12, 6);
		ctx->inited = 1;
		ctx->cur_mode = -1;
		ctx->cur_bri = -1;
	}
}

static void led_power_off(led_ctx_t *ctx) {
	if (ctx->powered != 0) {
		uart_send_byte(ctx, MODE_OFF, 3);
		vcc_write(0);
		ctx->powered = 0;
		ctx->inited = 0;
		ctx->cur_mode = MODE_OFF;
		ctx->cur_bri = 0;
	}
}

static void led_set_mode_bri(led_ctx_t *ctx, int mode_id, int bri, int repeat, bool force) {
	if (mode_id == MODE_OFF || bri == 0) {
		if (force || ctx->cur_mode != MODE_OFF) {
			if (ctx->powered == 1) {
				uart_send_byte(ctx, MODE_OFF, repeat);
			}
			ctx->cur_mode = MODE_OFF;
		}
		return;
	}

	led_ensure_powered(ctx);

	if (bri >= 1 && bri <= 4 && (force || ctx->cur_bri != bri)) {
		uint8_t b = (uint8_t)(51 - bri);
		uart_send_byte(ctx, b, repeat);
		ctx->cur_bri = bri;
		if (repeat == 1) usleep(1500);
	}
	if (mode_id >= 1 && (force || ctx->cur_mode != mode_id)) {
		uart_send_byte(ctx, (uint8_t)mode_id, repeat);
		ctx->cur_mode = mode_id;
	}
}

static void load_cfg(led_ctx_t *ctx) {
	ctx->cfg_mode = DEFAULT_MODE_ID;
	ctx->cfg_bri = DEFAULT_BRI;

	FILE *f = fopen(CFG_PATH, "r");
	if (!f) return;
	char line[128];
	while (fgets(line, sizeof(line), f)) {
		char *nl = strpbrk(line, "\r\n");
		if (nl) *nl = '\0';
		if (strncmp(line, "MODE=", 5) == 0) {
			int m = parse_mode_name(line + 5);
			if (m > 0) ctx->cfg_mode = m;
		} else if (strncmp(line, "BRI=", 4) == 0) {
			int b = normalize_bri(atoi(line + 4));
			ctx->cfg_bri = (b == 0) ? 1 : b;
		}
	}
	fclose(f);
}

static void apply_saved(led_ctx_t *ctx) {
	load_cfg(ctx);
	ctx->audio_active = false;
	if (ctx->cfg_mode == MODE_OFF) {
		led_power_off(ctx);
		return;
	}
	led_set_mode_bri(ctx, ctx->cfg_mode, ctx->cfg_bri, 6, true);
}

/* Map 0..255 RGB to (7-color mode_id, 0..4 hardware brightness) */
static void rgb_to_mcu(int r, int g, int b, int *out_mode, int *out_bri) {
	r = clamp_int(r, 0, 255);
	g = clamp_int(g, 0, 255);
	b = clamp_int(b, 0, 255);

	int peak = r;
	if (g > peak) peak = g;
	if (b > peak) peak = b;

	if (peak < 20) {
		*out_mode = MODE_OFF;
		*out_bri = 0;
		return;
	}

	if (peak < 85) *out_bri = 1;
	else if (peak < 150) *out_bri = 2;
	else if (peak < 210) *out_bri = 3;
	else *out_bri = 4;

	int thresh = peak / 2;
	int mask = ((r >= thresh) ? 1 : 0) |
	           ((g >= thresh) ? 2 : 0) |
	           ((b >= thresh) ? 4 : 0);

	/* mask bits: bit0=R, bit1=G, bit2=B */
	static const int mask_to_mode[8] = {
		MODE_OFF, /* 0: none */
		3,        /* 1: R */
		1,        /* 2: G */
		5,        /* 3: R+G (Yellow) */
		2,        /* 4: B */
		6,        /* 5: R+B (Magenta) */
		4,        /* 6: G+B (Cyan) */
		7         /* 7: R+G+B (White) */
	};
	*out_mode = mask_to_mode[mask];
}

static void handle_audio(led_ctx_t *ctx, int lvl, int has_bands, int bass, int mid, int treb) {
	static const int beat_palette[] = { 4, 6, 2, 5, 1, 3, 7 };
	const int palette_len = (int)(sizeof(beat_palette) / sizeof(beat_palette[0]));

	uint64_t t = now_ms();
	lvl = clamp_int(lvl, 0, 100);

	if (!ctx->audio_active) {
		ctx->audio_active = true;
		ctx->env = lvl;
		ctx->prev_env = lvl;
	} else {
		ctx->prev_env = ctx->env;
		if ((double)lvl > ctx->env)
			ctx->env = ctx->env * 0.25 + (double)lvl * 0.75;
		else
			ctx->env = ctx->env * 0.78 + (double)lvl * 0.22;
	}
	ctx->last_audio_ms = t;

	int bri;
	if (ctx->env < 8.0) bri = 0;
	else if (ctx->env < 33.0) bri = 1;
	else if (ctx->env < 58.0) bri = 2;
	else if (ctx->env < 82.0) bri = 3;
	else bri = 4;

	int mode;
	if (bri == 0) {
		mode = MODE_OFF;
	} else if (has_bands) {
		bass = clamp_int(bass, 0, 100);
		mid  = clamp_int(mid, 0, 100);
		treb = clamp_int(treb, 0, 100);
		if (lvl >= 88 && bass >= 68 && treb >= 58) {
			mode = 7; /* White peak flash */
		} else if (bass >= mid + 8 && bass >= treb + 8) {
			mode = (bass >= 72) ? 3 : 6; /* Red on heavy bass, Magenta on warm bass */
		} else if (treb >= mid + 8 && treb >= bass + 8) {
			mode = (treb >= 72) ? 2 : 4; /* Blue on sharp treble, Cyan otherwise */
		} else if (mid >= bass && mid >= treb) {
			mode = (mid >= 65) ? 5 : 1;  /* Yellow on punchy mid, Green otherwise */
		} else {
			mode = 4; /* Cyan balanced */
		}
	} else {
		if (((double)lvl - ctx->prev_env >= 20.0) && (t - ctx->last_beat_ms >= 220)) {
			ctx->beat_palette_idx = (ctx->beat_palette_idx + 1) % palette_len;
			ctx->last_beat_ms = t;
		}
		mode = beat_palette[ctx->beat_palette_idx];
	}

	if (mode == ctx->cur_mode && bri == ctx->cur_bri) return;
	if (t - ctx->last_stream_tx_ms < 15) return;

	led_set_mode_bri(ctx, mode, bri, 1, false);
	ctx->last_stream_tx_ms = t;
}

static void run_demo(led_ctx_t *ctx) {
	/* 4-second simulated music pulse across bass/mid/treble and bri 1..4 */
	static const struct { int lvl, b, m, t, ms; } seq[] = {
		{ 90, 95, 30, 20, 160 }, { 50, 50, 20, 15, 140 }, { 20, 20, 10, 10, 120 },
		{ 85, 30, 90, 30, 160 }, { 45, 20, 50, 20, 140 }, { 15, 10, 20, 10, 120 },
		{ 92, 25, 35, 95, 160 }, { 55, 20, 30, 60, 140 }, {  5,  0,  0,  0, 120 },
		{ 96, 85, 70, 75, 180 }, { 65, 65, 40, 30, 140 }, { 35, 40, 25, 20, 140 },
		{ 88, 90, 25, 20, 160 }, { 60, 25, 80, 30, 140 }, { 92, 30, 35, 90, 160 },
		{ 70, 55, 55, 55, 140 }, { 30, 30, 30, 30, 140 }, {  0,  0,  0,  0, 160 },
	};
	ctx->audio_active = false;
	for (size_t i = 0; i < sizeof(seq) / sizeof(seq[0]) && !g_quit; i++) {
		handle_audio(ctx, seq[i].lvl, 1, seq[i].b, seq[i].m, seq[i].t);
		usleep((useconds_t)seq[i].ms * 1000);
	}
	apply_saved(ctx);
}

static void handle_command(led_ctx_t *ctx, char *cmd) {
	while (*cmd && isspace((unsigned char)*cmd)) cmd++;
	char *end = cmd + strlen(cmd);
	while (end > cmd && isspace((unsigned char)end[-1])) *--end = '\0';
	if (!*cmd) return;

	char verb[32] = {0};
	char arg1[64] = {0};
	int a = 0, b = 0, c = 0, d = 0;

	if (sscanf(cmd, "%31s", verb) != 1) return;

	if (!strcasecmp(verb, "apply") || !strcasecmp(verb, "restore")) {
		apply_saved(ctx);
		return;
	}
	if (!strcasecmp(verb, "stop") || !strcasecmp(verb, "off")) {
		ctx->audio_active = false;
		led_power_off(ctx);
		return;
	}
	if (!strcasecmp(verb, "mode")) {
		if (sscanf(cmd, "%*s %63s", arg1) == 1) {
			int m = parse_mode_name(arg1);
			if (m > 0) {
				ctx->audio_active = false;
				if (m == MODE_OFF) {
					led_power_off(ctx);
				} else {
					int bri = (ctx->cur_bri >= 1 && ctx->cur_bri <= 4) ? ctx->cur_bri : ctx->cfg_bri;
					led_set_mode_bri(ctx, m, bri, 3, true);
				}
			}
		}
		return;
	}
	if (!strcasecmp(verb, "bri")) {
		if (sscanf(cmd, "%*s %d", &a) == 1) {
			int bri = normalize_bri(a);
			ctx->audio_active = false;
			if (bri == 0) {
				led_power_off(ctx);
			} else {
				int m = (ctx->cur_mode > 0 && ctx->cur_mode != MODE_OFF) ? ctx->cur_mode : ctx->cfg_mode;
				if (m == MODE_OFF) m = DEFAULT_MODE_ID;
				led_set_mode_bri(ctx, m, bri, 3, true);
			}
		}
		return;
	}
	if (!strcasecmp(verb, "rgb")) {
		if (sscanf(cmd, "%*s %d %d %d", &a, &b, &c) == 3) {
			int m = MODE_OFF, bri = 0;
			rgb_to_mcu(a, b, c, &m, &bri);
			ctx->audio_active = false;
			uint64_t t = now_ms();
			if (m == ctx->cur_mode && bri == ctx->cur_bri) return;
			if (t - ctx->last_stream_tx_ms < 15) return;
			led_set_mode_bri(ctx, m, bri, 1, false);
			ctx->last_stream_tx_ms = t;
		}
		return;
	}
	if (!strcasecmp(verb, "audio")) {
		int n = sscanf(cmd, "%*s %d %d %d %d", &a, &b, &c, &d);
		if (n == 1) handle_audio(ctx, a, 0, 0, 0, 0);
		else if (n >= 4) handle_audio(ctx, a, 1, b, c, d);
		return;
	}
	if (!strcasecmp(verb, "beat")) {
		int n = sscanf(cmd, "%*s %d %63s", &a, arg1);
		if (n >= 1) {
			int bri = normalize_bri(a <= 4 ? a : (1 + (clamp_int(a, 1, 100) * 3) / 100));
			if (a <= 0) bri = 0;
			int m = (n >= 2) ? parse_mode_name(arg1) : ctx->cur_mode;
			if (m <= 0) m = DEFAULT_MODE_ID;
			ctx->audio_active = false;
			led_set_mode_bri(ctx, m, bri, 1, false);
		}
		return;
	}
	if (!strcasecmp(verb, "demo")) {
		run_demo(ctx);
		return;
	}
}

static int run_daemon(void) {
	signal(SIGTERM, on_signal);
	signal(SIGINT, on_signal);
	signal(SIGPIPE, SIG_IGN);

	unlink(SOCK_PATH);
	int sfd = socket(AF_UNIX, SOCK_DGRAM, 0);
	if (sfd < 0) {
		perror("baseos-ledd: socket");
		return 1;
	}

	struct sockaddr_un addr;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

	if (bind(sfd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
		perror("baseos-ledd: bind");
		close(sfd);
		return 1;
	}
	chmod(SOCK_PATH, 0666);

	led_ctx_t ctx;
	memset(&ctx, 0, sizeof(ctx));
	ctx.uart_fd = -1;
	ctx.powered = -1;
	ctx.cur_mode = -1;
	ctx.cur_bri = -1;

	apply_saved(&ctx);

	struct pollfd pfd;
	pfd.fd = sfd;
	pfd.events = POLLIN;

	char buf[256];
	while (!g_quit) {
		int timeout = ctx.audio_active ? 200 : 2000;
		int pr = poll(&pfd, 1, timeout);
		if (pr > 0 && (pfd.revents & POLLIN)) {
			ssize_t n = recv(sfd, buf, sizeof(buf) - 1, 0);
			if (n > 0) {
				buf[n] = '\0';
				handle_command(&ctx, buf);
			}
		} else if (pr == 0 && ctx.audio_active) {
			/* Auto-restore user's saved static mode after 3s of audio silence */
			if (now_ms() - ctx.last_audio_ms >= 3000) {
				apply_saved(&ctx);
			}
		}
	}

	if (ctx.uart_fd >= 0) close(ctx.uart_fd);
	close(sfd);
	unlink(SOCK_PATH);
	return 0;
}

static int send_to_daemon(const char *cmd) {
	int fd = socket(AF_UNIX, SOCK_DGRAM, 0);
	if (fd < 0) return -1;

	struct sockaddr_un addr;
	memset(&addr, 0, sizeof(addr));
	addr.sun_family = AF_UNIX;
	strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

	ssize_t n = sendto(fd, cmd, strlen(cmd), MSG_DONTWAIT,
	                   (struct sockaddr *)&addr, sizeof(addr));
	close(fd);
	return (n >= 0) ? 0 : -1;
}

static int run_direct(const char *cmd_in) {
	led_ctx_t ctx;
	memset(&ctx, 0, sizeof(ctx));
	ctx.uart_fd = -1;
	ctx.powered = -1;
	ctx.cur_mode = -1;
	ctx.cur_bri = -1;
	load_cfg(&ctx);

	char buf[256];
	snprintf(buf, sizeof(buf), "%s", cmd_in);
	handle_command(&ctx, buf);
	if (ctx.uart_fd >= 0) close(ctx.uart_fd);
	return 0;
}

int main(int argc, char **argv) {
	if (argc >= 2 && strcmp(argv[1], "--daemon") == 0) {
		return run_daemon();
	}
	if (argc >= 3 && strcmp(argv[1], "--send") == 0) {
		if (send_to_daemon(argv[2]) == 0) return 0;
		return run_direct(argv[2]);
	}
	if (argc >= 3 && strcmp(argv[1], "--direct") == 0) {
		return run_direct(argv[2]);
	}

	fprintf(stderr,
		"usage:\n"
		"  baseos-ledd --daemon\n"
		"  baseos-ledd --send \"<mode|bri|rgb|audio|beat|demo|apply|restore|off|stop> ...\"\n"
		"  baseos-ledd --direct \"<cmd>\"\n");
	return 2;
}
