/*
 * baseos-ledd -- Native Pocket AIS (RK3562) joystick RGB LED daemon & client.
 *
 * Speaks the Pocket AIS UART1 (/dev/ttyS1, 9600 8N1) 1-byte MCU protocol
 * directly with zero dependency on stock eMMC binaries, and exposes a
 * low-latency Unix datagram socket (/run/baseos-led.sock) for frontends to
 * drive static modes, RGB frames, and smooth music-reactive lighting.
 *
 * Hardware-verified Pocket AIS UART1 protocol:
 *   UART:   /dev/ttyS1, 9600 8N1, write-only
 *   Power:  /sys/kernel/debug/regulator/vcc-led/enable (0/1)
 *   Init:   0x20=4, 0x21=8, 0x22=12 (Pocket AIS), 0x23=16 LEDs
 *   Modes:  1=G, 2=B, 3=R, 4=Cyan, 5=Yellow, 6=Magenta, 7=White,
 *           8=Rainbow scroll, 9=Off, 17..23=Breath color, 24=Breath rainbow
 *   Bri:    4 hardware levels 1..4 -> bytes 51..48 (0x33..0x30, byte = 52 - level)
 *           (1=25%/0x33, 2=50%/0x32, 3=75%/0x31, 4=100%/0x30; 0=off)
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
#define SOCK_PATH           "/run/fluxos-led.sock"
#define LEGACY_SOCK_PATH    "/run/baseos-led.sock"
#define CFG_PATH            "/data/led.conf"
#define SHUTDOWN_GUARD_PATH "/run/baseos-shutting-down"
#define BOOT_FX_DONE_PATH   "/run/baseos-ledd-boot-done"

#define CMD_INIT_12      0x22
#define MODE_WHITE       7
#define MODE_OFF         9
#define MODE_BREATH_C    20
#define MODE_BREATH_M    22
#define MODE_BREATH_W    23

/* Hardware-calibrated Pocket AIS MCU native breath timings by bri (1..4):
 * MCU scans 0 -> max_pwm(bri) -> 0 at fixed step rate, always starting at 0% (dark):
 *   bri=1: ~1.33s cycle (~665ms half)
 *   bri=2: ~2.50s cycle (~1250ms half)
 *   bri=3: ~4.25s cycle (~2125ms half, centered in 4250-4300ms sweet spot)
 *   bri=4: ~5.70s cycle (~2850ms half) */
/* Default boot white breath uses bri=2 (~2.50s cycle) to match Wave 1-4 ~2.5s cold boot;
 * users can tune BOOT_CYCLE_MS in [1100..4800] and per-tier BREATH_CYCLE_1..4. */
#define BOOT_WHITE_BRI_DEFAULT 2
#define BOOT_CYCLE_MS_DEFAULT  2500
#define BOOT_CYCLE_MS_MIN      1100
#define BOOT_CYCLE_MS_MAX      4800
static const uint64_t k_breath_cycle_ms[5]     = { 0, 1330, 2500, 4250, 5700 };
static const uint64_t k_breath_cycle_min_ms[5] = { 0,  900, 1800, 3200, 4200 };
static const uint64_t k_breath_cycle_max_ms[5] = { 0, 2200, 3600, 5400, 7500 };

static int boot_white_bri_for_cycle(uint64_t cycle_ms) {
	if (cycle_ms < 1900) return 1; /* ~1.33s hardware MCU cycle */
	if (cycle_ms < 3400) return 2; /* ~2.50s hardware MCU cycle (default) */
	return 3;                      /* ~4.25s hardware MCU cycle (slow/legacy) */
}

typedef enum {
	BOOT_FX_NONE = 0,
	BOOT_FX_WAIT_FRONTEND,
	BOOT_FX_WAIT_WHITE_TROUGH,
	BOOT_FX_FADE_IN_TARGET
} boot_fx_state_t;
#define BRI_MAX          4
#define DEFAULT_MODE_ID  4
#define DEFAULT_BRI      3

/* Adjacent RGB color wheel: only 1 RGB channel toggles per step */
static const int k_wheel_modes[6] = {
	3, /* Red     (R)   */
	5, /* Yellow  (R+G) */
	1, /* Green   (G)   */
	4, /* Cyan    (G+B) */
	2, /* Blue    (B)   */
	6  /* Magenta (R+B) */
};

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
	if (raw <= BRI_MAX) return raw;
	if (raw > 255) raw = 255;
	return 1 + ((raw - 1) * (BRI_MAX - 1)) / 254;
}

static int static_to_breath(int mode_id) {
	if (mode_id >= 1 && mode_id <= 7) return mode_id + 16;
	return 24; /* rainbow breath */
}

static int parse_mode_name(const char *s) {
	if (!s || !*s) return -1;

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
	int last_active_mode;
	int pre_audio_mode;
	int pre_audio_bri;
	uint64_t mode_start_ms;

	/* Saved persistent config */
	int cfg_mode;
	int cfg_bri;
	uint64_t cfg_boot_cycle_ms;
	uint64_t cfg_breath_cycle_ms[5]; /* 0 = auto-scale from BOOT_CYCLE_MS */

	/* Smooth music-reactive state */
	bool audio_active;
	bool audio_breathing;
	double env;
	double prev_env;
	int wheel_idx;        /* 0..5 along adjacent color wheel */
	int target_wheel_idx; /* target hue index for 1-step-at-a-time glide */
	uint64_t last_beat_ms;
	uint64_t last_hue_step_ms;
	uint64_t quiet_since_ms;
	uint64_t last_audio_ms;
	uint64_t last_stream_tx_ms;

	/* Smooth boot handoff: native MCU white breath -> trough -> native target breath */
	boot_fx_state_t boot_fx_state;
	int boot_target_mode;
	int boot_target_bri;
	uint64_t boot_preview_cycle_ms;
	uint64_t boot_fx_next_ms;
	uint64_t boot_fx_deadline_ms;

	/* Deferred trough-aligned color switch when already in native MCU breath mode */
	int pending_breath_mode;
	int pending_breath_bri;
	uint64_t pending_breath_switch_ms;

	/* Interactive trough-aligned platform color-switch calibration preview (cyan -> magenta -> restore) */
	int test_switch_step;
	int test_switch_bri;
	uint64_t test_switch_cycle_ms;
	int test_switch_restore_mode;
	int test_switch_restore_bri;
	uint64_t test_switch_next_ms;

	/* Deferred restore: prevents pre-poweroff `restore` from flashing white */
	uint64_t pending_restore_ms;
} led_ctx_t;

static void clear_pending_breath(led_ctx_t *ctx) {
	ctx->pending_breath_mode = 0;
	ctx->pending_breath_bri = 0;
	ctx->pending_breath_switch_ms = 0;
}

static void clear_test_switch(led_ctx_t *ctx) {
	ctx->test_switch_step = 0;
	ctx->test_switch_bri = 0;
	ctx->test_switch_cycle_ms = 0;
	ctx->test_switch_restore_mode = 0;
	ctx->test_switch_restore_bri = 0;
	ctx->test_switch_next_ms = 0;
}

static bool is_shutting_down(void) {
	return access(SHUTDOWN_GUARD_PATH, F_OK) == 0;
}

static bool is_breath_mode(int mode_id) {
	return mode_id >= 17 && mode_id <= 24;
}

static bool is_single_color_breath(int mode_id) {
	return mode_id >= 17 && mode_id <= 23;
}

static uint64_t effective_boot_cycle_ms(const led_ctx_t *ctx) {
	if (ctx->boot_preview_cycle_ms >= BOOT_CYCLE_MS_MIN &&
	    ctx->boot_preview_cycle_ms <= BOOT_CYCLE_MS_MAX) {
		return ctx->boot_preview_cycle_ms;
	}
	if (ctx->cfg_boot_cycle_ms >= BOOT_CYCLE_MS_MIN &&
	    ctx->cfg_boot_cycle_ms <= BOOT_CYCLE_MS_MAX) {
		return ctx->cfg_boot_cycle_ms;
	}
	return BOOT_CYCLE_MS_DEFAULT;
}

static uint64_t effective_breath_cycle_ms(const led_ctx_t *ctx, int bri) {
	bri = clamp_int(bri, 1, BRI_MAX);
	if (ctx->cfg_breath_cycle_ms[bri] >= k_breath_cycle_min_ms[bri] &&
	    ctx->cfg_breath_cycle_ms[bri] <= k_breath_cycle_max_ms[bri]) {
		return ctx->cfg_breath_cycle_ms[bri];
	}
	/* Auto-scale by the crystal-offset ratio calibrated in BOOT_CYCLE_MS (clamped to +-15%). */
	uint64_t boot_ms = effective_boot_cycle_ms(ctx);
	int boot_bri = boot_white_bri_for_cycle(boot_ms);
	uint64_t boot_nom = k_breath_cycle_ms[boot_bri];
	uint64_t nom = k_breath_cycle_ms[bri];
	uint64_t scaled = (nom * boot_ms + boot_nom / 2) / boot_nom;
	uint64_t lo = (nom * 85) / 100;
	uint64_t hi = (nom * 115) / 100;
	if (scaled < lo) scaled = lo;
	if (scaled > hi) scaled = hi;
	if (scaled < k_breath_cycle_min_ms[bri]) scaled = k_breath_cycle_min_ms[bri];
	if (scaled > k_breath_cycle_max_ms[bri]) scaled = k_breath_cycle_max_ms[bri];
	return scaled;
}

static uint64_t breath_ms_to_trough(const led_ctx_t *ctx, uint64_t t, bool require_first_peak) {
	int bri = clamp_int(ctx->cur_bri, 1, BRI_MAX);
	uint64_t cycle = (ctx->cur_mode == MODE_BREATH_W && ctx->boot_fx_state != BOOT_FX_NONE)
	                 ? effective_boot_cycle_ms(ctx)
	                 : effective_breath_cycle_ms(ctx, bri);
	uint64_t half  = cycle / 2;
	if (ctx->mode_start_ms == 0 || t <= ctx->mode_start_ms) return cycle;
	uint64_t elapsed = t - ctx->mode_start_ms;
	if (require_first_peak && elapsed < half) {
		return cycle - elapsed;
	}
	uint64_t phase = elapsed % cycle;
	uint64_t trough_early = (cycle >= 2000) ? 100 : 70;
	if (phase <= trough_early || phase >= cycle - 25) return 0;
	return cycle - phase;
}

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
		/* 3 bytes at 9600 8N1 take ~3.1 ms; fixed sleep avoids any TTY tcdrain hang. */
		usleep(12000);
		vcc_write(0);
		ctx->powered = 0;
		ctx->inited = 0;
		ctx->cur_mode = MODE_OFF;
		ctx->cur_bri = 0;
		ctx->mode_start_ms = 0;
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

	if (bri >= 1 && bri <= BRI_MAX && (force || ctx->cur_bri != bri)) {
		/* Hardware-verified 4 levels: 1=51(0x33), 2=50(0x32), 3=49(0x31), 4=48(0x30) */
		uint8_t b = (uint8_t)(52 - bri);
		uart_send_byte(ctx, b, repeat);
		ctx->cur_bri = bri;
		if (repeat == 1) usleep(1500);
	}
	if (mode_id >= 1 && (force || ctx->cur_mode != mode_id)) {
		ctx->mode_start_ms = now_ms();
		uart_send_byte(ctx, (uint8_t)mode_id, repeat);
		ctx->cur_mode = mode_id;
	}
	if (mode_id >= 1 && mode_id != MODE_OFF && !ctx->audio_active) {
		ctx->last_active_mode = mode_id;
	}
}

static void pending_breath_tick(led_ctx_t *ctx) {
	if (ctx->pending_breath_mode == 0) return;
	if (is_shutting_down() || ctx->boot_fx_state != BOOT_FX_NONE || ctx->powered != 1) {
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		return;
	}
	if (now_ms() < ctx->pending_breath_switch_ms) return;
	int m = ctx->pending_breath_mode;
	int bri = clamp_int(ctx->pending_breath_bri, 1, BRI_MAX);
	clear_pending_breath(ctx);
	if (m != ctx->cur_mode || bri != ctx->cur_bri) {
		led_set_mode_bri(ctx, m, bri, 3, true);
	}
}

static void test_switch_tick(led_ctx_t *ctx) {
	if (ctx->test_switch_step == 0) return;
	if (is_shutting_down() || ctx->boot_fx_state != BOOT_FX_NONE || ctx->powered != 1) {
		clear_test_switch(ctx);
		return;
	}
	uint64_t t = now_ms();
	if (t < ctx->test_switch_next_ms) return;
	if (ctx->test_switch_step == 1) {
		led_set_mode_bri(ctx, MODE_BREATH_M, ctx->test_switch_bri, 3, true);
		ctx->test_switch_step = 2;
		ctx->test_switch_next_ms = ctx->mode_start_ms + ctx->test_switch_cycle_ms;
		return;
	}
	int rm = ctx->test_switch_restore_mode;
	int rb = clamp_int(ctx->test_switch_restore_bri, 1, BRI_MAX);
	clear_test_switch(ctx);
	if (rm == MODE_OFF || rb <= 0) {
		led_power_off(ctx);
	} else {
		led_set_mode_bri(ctx, rm, rb, 3, true);
	}
}

/* Re-anchor single-color native breath right at the 0% dark trough after each cycle
 * so open-loop MCU RC oscillator error never accumulates across long menu idle periods. */
static void breath_resync_tick(led_ctx_t *ctx) {
	if (ctx->powered != 1 || ctx->boot_fx_state != BOOT_FX_NONE ||
	    ctx->test_switch_step != 0 || ctx->pending_breath_mode != 0 ||
	    ctx->audio_active || !is_single_color_breath(ctx->cur_mode) ||
	    ctx->mode_start_ms == 0 || is_shutting_down()) {
		return;
	}
	uint64_t cycle = effective_breath_cycle_ms(ctx, ctx->cur_bri);
	uint64_t t = now_ms();
	if (t >= ctx->mode_start_ms + cycle) {
		ctx->mode_start_ms = t;
		uart_send_byte(ctx, (uint8_t)ctx->cur_mode, 1);
	}
}

/* Crisp screen-synchronized power off: avoids discrete 4-step dimming and
 * single-wire UART1 open-loop breath phase drift on shutdown/reboot. */
static void led_fade_out_and_power_off(led_ctx_t *ctx) {
	led_power_off(ctx);
}

static void load_cfg(led_ctx_t *ctx) {
	ctx->cfg_mode = DEFAULT_MODE_ID;
	ctx->cfg_bri = DEFAULT_BRI;
	ctx->cfg_boot_cycle_ms = BOOT_CYCLE_MS_DEFAULT;
	memset(ctx->cfg_breath_cycle_ms, 0, sizeof(ctx->cfg_breath_cycle_ms));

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
		} else if (strncmp(line, "BOOT_CYCLE_MS=", 14) == 0) {
			long v = strtol(line + 14, NULL, 10);
			if (v > 0) {
				ctx->cfg_boot_cycle_ms = (uint64_t)clamp_int((int)v, BOOT_CYCLE_MS_MIN, BOOT_CYCLE_MS_MAX);
			}
		} else if (strncmp(line, "BREATH_CYCLE_", 13) == 0 &&
		           line[13] >= '1' && line[13] <= '4' && line[14] == '=') {
			int tier = line[13] - '0';
			long v = strtol(line + 15, NULL, 10);
			if (v > 0) {
				ctx->cfg_breath_cycle_ms[tier] = (uint64_t)clamp_int(
					(int)v, (int)k_breath_cycle_min_ms[tier], (int)k_breath_cycle_max_ms[tier]);
			}
		}
	}
	fclose(f);
}

static void apply_saved(led_ctx_t *ctx) {
	load_cfg(ctx);
	ctx->audio_active = false;
	ctx->audio_breathing = false;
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

	static const int mask_to_mode[8] = {
		MODE_OFF, 3, 1, 5, 2, 6, 4, 7
	};
	*out_mode = mask_to_mode[mask];
}

/* Advance wheel_idx by at most 1 adjacent step toward target_idx */
static int step_wheel_toward(int cur, int target) {
	if (cur == target) return cur;
	int cw  = (target - cur + 6) % 6;
	int ccw = (cur - target + 6) % 6;
	return (cw <= ccw) ? ((cur + 1) % 6) : ((cur + 5) % 6);
}

static void handle_audio(led_ctx_t *ctx, int lvl, int has_bands, int bass, int mid, int treb, int locked_mode) {
	uint64_t t = now_ms();
	lvl = clamp_int(lvl, 0, 100);
	bool lock_color = (locked_mode >= 1 && locked_mode <= 7);

	if (!ctx->audio_active) {
		ctx->pre_audio_mode = (ctx->cur_mode > 0 && ctx->cur_mode != MODE_OFF)
		                      ? ctx->cur_mode
		                      : ((ctx->last_active_mode > 0 && ctx->last_active_mode != MODE_OFF)
		                         ? ctx->last_active_mode : ctx->cfg_mode);
		ctx->pre_audio_bri = (ctx->cur_bri >= 1 && ctx->cur_bri <= BRI_MAX)
		                     ? ctx->cur_bri : ctx->cfg_bri;
		ctx->audio_active = true;
		ctx->audio_breathing = false;
		ctx->env = lvl;
		ctx->prev_env = lvl;
		ctx->wheel_idx = 3; /* Start at Cyan */
		ctx->target_wheel_idx = 3;
		ctx->quiet_since_ms = 0;
	} else {
		ctx->prev_env = ctx->env;
		if ((double)lvl > ctx->env)
			ctx->env = ctx->env * 0.45 + (double)lvl * 0.55;
		else
			ctx->env = ctx->env * 0.84 + (double)lvl * 0.16;
	}
	ctx->last_audio_ms = t;

	/* Quiet passage -> smoothly enter native MCU stepless breathing after 1.5s */
	if (ctx->env < 10.0) {
		if (ctx->quiet_since_ms == 0) ctx->quiet_since_ms = t;
		if (t - ctx->quiet_since_ms >= 1500) {
			int base_mode = lock_color ? locked_mode : k_wheel_modes[ctx->wheel_idx];
			int bm = static_to_breath(base_mode);
			if (!ctx->audio_breathing || ctx->cur_mode != bm) {
				led_set_mode_bri(ctx, bm, 1, 2, false);
				ctx->audio_breathing = true;
			}
			return;
		}
	} else {
		ctx->quiet_since_ms = 0;
		ctx->audio_breathing = false;
	}

	/* Map envelope 0..100 to 4 hardware levels 1..4 (keeps soft level-1 glow, no blackouts) */
	int bri;
	if (ctx->env < 28.0) bri = 1;
	else if (ctx->env < 54.0) bri = 2;
	else if (ctx->env < 78.0) bri = 3;
	else bri = 4;

	int mode;
	if (lock_color) {
		mode = locked_mode;
	} else {
		/* Pick target hue on the 6-step color wheel, stepping only 1 adjacent hue at a time */
		if (has_bands) {
			bass = clamp_int(bass, 0, 100);
			mid  = clamp_int(mid, 0, 100);
			treb = clamp_int(treb, 0, 100);
			if (bass >= mid + 10 && bass >= treb + 10) {
				ctx->target_wheel_idx = (bass >= 75) ? 0 : 5; /* Red / Magenta */
			} else if (mid >= bass + 6 && mid >= treb + 6) {
				ctx->target_wheel_idx = (mid >= 70) ? 1 : 2;  /* Yellow / Green */
			} else if (treb >= bass + 10 && treb >= mid + 10) {
				ctx->target_wheel_idx = (treb >= 75) ? 4 : 3; /* Blue / Cyan */
			}
		} else {
			if (((double)lvl - ctx->prev_env >= 18.0) && (t - ctx->last_beat_ms >= 350)) {
				ctx->target_wheel_idx = (ctx->wheel_idx + 1) % 6;
				ctx->last_beat_ms = t;
			}
		}

		if (ctx->wheel_idx != ctx->target_wheel_idx && (t - ctx->last_hue_step_ms >= 180)) {
			ctx->wheel_idx = step_wheel_toward(ctx->wheel_idx, ctx->target_wheel_idx);
			ctx->last_hue_step_ms = t;
		}

		mode = k_wheel_modes[ctx->wheel_idx];
	}

	if (mode == ctx->cur_mode && bri == ctx->cur_bri) return;
	if (t - ctx->last_stream_tx_ms < 25) return;

	led_set_mode_bri(ctx, mode, bri, 1, false);
	ctx->last_stream_tx_ms = t;
}

static void run_demo(led_ctx_t *ctx) {
	/* Smooth 4-level brightness pulse + adjacent color-wheel glide (~4.6s) */
	ctx->audio_active = false;
	ctx->audio_breathing = false;
	led_ensure_powered(ctx);

	static const int ramp[] = { 1, 2, 3, 4, 3, 2, 1 };
	for (int w = 0; w < 6 && !g_quit; w++) {
		int mode = k_wheel_modes[w];
		for (size_t i = 0; i < sizeof(ramp) / sizeof(ramp[0]) && !g_quit; i++) {
			led_set_mode_bri(ctx, mode, ramp[i], 1, false);
			usleep(110000);
		}
	}
	apply_saved(ctx);
}

static void boot_fx_tick(led_ctx_t *ctx);

static void boot_fx_begin_handoff(led_ctx_t *ctx) {
	/* Boot white is already running MCU native breath_w (0%->100%->0% in ~2s).
	 * Let it smoothly finish exhaling to the dark trough (0%) before switching
	 * seamlessly into the frontend's color. */
	uint64_t t = now_ms();
	uint64_t rem = breath_ms_to_trough(ctx, t, true);
	ctx->boot_fx_state = BOOT_FX_WAIT_WHITE_TROUGH;
	ctx->boot_fx_next_ms = t + rem;
	boot_fx_tick(ctx);
}

static void boot_fx_tick(led_ctx_t *ctx) {
	if (ctx->boot_fx_state == BOOT_FX_NONE) return;
	if (is_shutting_down()) {
		ctx->boot_fx_state = BOOT_FX_NONE;
		ctx->boot_preview_cycle_ms = 0;
		led_fade_out_and_power_off(ctx);
		return;
	}
	uint64_t t = now_ms();

	if (ctx->boot_fx_state == BOOT_FX_WAIT_FRONTEND) {
		if (t >= ctx->boot_fx_deadline_ms) {
			boot_fx_begin_handoff(ctx);
		}
		return;
	}

	if (t < ctx->boot_fx_next_ms) return;

	if (ctx->boot_fx_state == BOOT_FX_WAIT_WHITE_TROUGH) {
		int target_mode = ctx->boot_target_mode;
		int target_bri = clamp_int(ctx->boot_target_bri, 1, BRI_MAX);
		if (target_mode == MODE_OFF || ctx->boot_target_bri <= 0) {
			led_power_off(ctx);
			ctx->boot_fx_state = BOOT_FX_NONE;
			ctx->boot_preview_cycle_ms = 0;
			return;
		}
		if (is_breath_mode(target_mode)) {
			/* Target is already a native MCU breath mode (17..24): switch once
			 * at the dark trough so it inhales smoothly and keeps breathing
			 * continuously with zero flash and zero second switch. */
			led_set_mode_bri(ctx, target_mode, target_bri, 3, true);
			ctx->boot_fx_state = BOOT_FX_NONE;
			ctx->boot_preview_cycle_ms = 0;
			return;
		}
		if (target_mode == 8) {
			/* Rainbow scroll: start cleanly from the dark trough. */
			led_set_mode_bri(ctx, target_mode, target_bri, 3, true);
			ctx->boot_fx_state = BOOT_FX_NONE;
			ctx->boot_preview_cycle_ms = 0;
			return;
		}
		/* Static color target (1..7): inhale steplessly via MCU breath_<color>
		 * from 0% to peak (100%, calibrated k_breath_half_ms[target_bri]), then
		 * lock seamlessly onto the static color. */
		int breath_mode = static_to_breath(target_mode);
		led_set_mode_bri(ctx, breath_mode, target_bri, 3, true);
		ctx->boot_fx_state = BOOT_FX_FADE_IN_TARGET;
		ctx->boot_fx_next_ms = now_ms() + (effective_breath_cycle_ms(ctx, target_bri) / 2);
		return;
	}

	if (ctx->boot_fx_state == BOOT_FX_FADE_IN_TARGET) {
		int target_mode = ctx->boot_target_mode;
		int target_bri = clamp_int(ctx->boot_target_bri, 1, BRI_MAX);
		if (target_mode == MODE_OFF || ctx->boot_target_bri <= 0) {
			led_power_off(ctx);
		} else if (is_breath_mode(target_mode)) {
			if (ctx->cur_mode != target_mode || ctx->cur_bri != target_bri) {
				led_set_mode_bri(ctx, target_mode, target_bri, 3, true);
			}
		} else {
			/* Peak (100%) reached: lock seamlessly onto the static color. */
			led_set_mode_bri(ctx, target_mode, target_bri, 3, true);
		}
		ctx->boot_fx_state = BOOT_FX_NONE;
		ctx->boot_preview_cycle_ms = 0;
	}
}

static void boot_fx_start_or_apply(led_ctx_t *ctx) {
	load_cfg(ctx);
	ctx->audio_active = false;
	ctx->audio_breathing = false;
	if (is_shutting_down()) {
		led_power_off(ctx);
		return;
	}
	/* Run once per boot: drive MCU native white stepless breathing at the
	 * brightness tier matching BOOT_CYCLE_MS (default bri=2, ~2.50s cycle),
	 * then hand off right at the 0% dark trough into the frontend's color. */
	if (access(BOOT_FX_DONE_PATH, F_OK) != 0) {
		int mfd = open(BOOT_FX_DONE_PATH, O_WRONLY | O_CREAT | O_TRUNC, 0644);
		if (mfd >= 0) close(mfd);
		int boot_bri = boot_white_bri_for_cycle(effective_boot_cycle_ms(ctx));
		led_set_mode_bri(ctx, MODE_BREATH_W, boot_bri, 3, true);
		ctx->boot_target_mode = ctx->cfg_mode;
		ctx->boot_target_bri = ctx->cfg_bri;
		ctx->boot_fx_state = BOOT_FX_WAIT_FRONTEND;
		ctx->boot_fx_deadline_ms = now_ms() + 5000;
		return;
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

	if (!strcasecmp(verb, "stop")) {
		ctx->pending_restore_ms = 0;
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		ctx->audio_active = false;
		ctx->audio_breathing = false;
		ctx->boot_fx_state = BOOT_FX_NONE;
		led_fade_out_and_power_off(ctx);
		g_quit = 1;
		return;
	}
	if (!strcasecmp(verb, "off")) {
		ctx->pending_restore_ms = 0;
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		ctx->audio_active = false;
		ctx->audio_breathing = false;
		ctx->boot_fx_state = BOOT_FX_NONE;
		led_power_off(ctx);
		if (is_shutting_down()) {
			g_quit = 1;
		}
		return;
	}

	/* Never re-enable LEDs once power-quiesce has entered shutdown. */
	if (is_shutting_down()) {
		ctx->pending_restore_ms = 0;
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		ctx->boot_fx_state = BOOT_FX_NONE;
		return;
	}

	if (!strcasecmp(verb, "restore")) {
		if (ctx->boot_fx_state != BOOT_FX_NONE) {
			load_cfg(ctx);
			ctx->boot_target_mode = ctx->cfg_mode;
			ctx->boot_target_bri = ctx->cfg_bri;
			return;
		}
		/* Defer restore by 250 ms: frontends often call `restore` right before
		 * invoking `poweroff`, so waiting briefly lets `stop` cancel it and fade
		 * out smoothly from the active frontend color without flashing white. */
		ctx->pending_restore_ms = now_ms() + 250;
		return;
	}
	if (!strcasecmp(verb, "apply")) {
		ctx->pending_restore_ms = 0;
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		if (ctx->boot_fx_state != BOOT_FX_NONE) {
			load_cfg(ctx);
			ctx->boot_target_mode = ctx->cfg_mode;
			ctx->boot_target_bri = ctx->cfg_bri;
			return;
		}
		apply_saved(ctx);
		return;
	}
	if (!strcasecmp(verb, "mode")) {
		if (sscanf(cmd, "%*s %63s", arg1) == 1) {
			int m = parse_mode_name(arg1);
			if (m > 0) {
				ctx->pending_restore_ms = 0;
				clear_test_switch(ctx);
				ctx->audio_active = false;
				ctx->audio_breathing = false;
				if (ctx->boot_fx_state != BOOT_FX_NONE) {
					ctx->boot_target_mode = m;
					if (ctx->boot_fx_state == BOOT_FX_WAIT_FRONTEND && m != MODE_OFF) {
						boot_fx_begin_handoff(ctx);
					}
					return;
				}
				if (m == MODE_OFF) {
					clear_pending_breath(ctx);
					clear_test_switch(ctx);
					led_power_off(ctx);
				} else if (ctx->powered == 1 && is_breath_mode(ctx->cur_mode) && is_breath_mode(m)) {
					int bri = (ctx->cur_bri >= 1 && ctx->cur_bri <= BRI_MAX) ? ctx->cur_bri : ctx->cfg_bri;
					if (m == ctx->cur_mode) {
						/* Switched back to current breath color before trough: cancel pending switch cleanly. */
						clear_pending_breath(ctx);
						clear_test_switch(ctx);
					} else if (ctx->pending_breath_mode != 0) {
						/* Rapid platform switching: keep trough deadline, update target to latest color. */
						ctx->pending_breath_mode = m;
						ctx->pending_breath_bri = bri;
					} else {
						uint64_t t = now_ms();
						uint64_t rem = breath_ms_to_trough(ctx, t, false);
						if (rem == 0) {
							led_set_mode_bri(ctx, m, bri, 3, true);
						} else {
							ctx->pending_breath_mode = m;
							ctx->pending_breath_bri = bri;
							ctx->pending_breath_switch_ms = t + rem;
						}
					}
				} else {
					clear_pending_breath(ctx);
					clear_test_switch(ctx);
					int bri = (ctx->cur_bri >= 1 && ctx->cur_bri <= BRI_MAX) ? ctx->cur_bri : ctx->cfg_bri;
					led_set_mode_bri(ctx, m, bri, 3, true);
				}
			}
		}
		return;
	}
	if (!strcasecmp(verb, "bri")) {
		if (sscanf(cmd, "%*s %d", &a) == 1) {
			int bri = normalize_bri(a);
			ctx->pending_restore_ms = 0;
			clear_test_switch(ctx);
			ctx->audio_active = false;
			ctx->audio_breathing = false;
			if (ctx->boot_fx_state != BOOT_FX_NONE) {
				ctx->boot_target_bri = bri;
				if (bri == 0) ctx->boot_target_mode = MODE_OFF;
				return;
			}
			if (bri == 0) {
				clear_pending_breath(ctx);
				clear_test_switch(ctx);
				led_power_off(ctx);
			} else if (ctx->powered == 1 && ctx->cur_mode > 0 && ctx->cur_mode != MODE_OFF && bri == ctx->cur_bri) {
				/* Redundant brightness command: preserve active breath phase and any queued trough switch. */
				return;
			} else {
				int m = (ctx->pending_breath_mode > 0)
				        ? ctx->pending_breath_mode
				        : ((ctx->cur_mode > 0 && ctx->cur_mode != MODE_OFF)
				           ? ctx->cur_mode
				           : ((ctx->last_active_mode > 0 && ctx->last_active_mode != MODE_OFF)
				              ? ctx->last_active_mode : ctx->cfg_mode));
				if (m == MODE_OFF) m = DEFAULT_MODE_ID;
				clear_pending_breath(ctx);
				clear_test_switch(ctx);
				led_set_mode_bri(ctx, m, bri, 3, true);
			}
		}
		return;
	}
	if (!strcasecmp(verb, "rgb")) {
		if (sscanf(cmd, "%*s %d %d %d", &a, &b, &c) == 3) {
			int m = MODE_OFF, bri = 0;
			rgb_to_mcu(a, b, c, &m, &bri);
			ctx->pending_restore_ms = 0;
			clear_pending_breath(ctx);
			clear_test_switch(ctx);
			ctx->audio_active = false;
			ctx->audio_breathing = false;
			if (ctx->boot_fx_state != BOOT_FX_NONE) {
				ctx->boot_target_mode = m;
				ctx->boot_target_bri = bri;
				if (ctx->boot_fx_state == BOOT_FX_WAIT_FRONTEND && m != MODE_OFF && bri > 0) {
					boot_fx_begin_handoff(ctx);
				}
				return;
			}
			uint64_t t = now_ms();
			if (m == ctx->cur_mode && bri == ctx->cur_bri) return;
			if (t - ctx->last_stream_tx_ms < 15) return;
			led_set_mode_bri(ctx, m, bri, 1, false);
			ctx->last_stream_tx_ms = t;
		}
		return;
	}
	if (!strcasecmp(verb, "audio")) {
		if (ctx->boot_fx_state != BOOT_FX_NONE) return;
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		int n = sscanf(cmd, "%*s %d %d %d %d", &a, &b, &c, &d);
		if (n == 1) handle_audio(ctx, a, 0, 0, 0, 0, 0);
		else if (n >= 4) handle_audio(ctx, a, 1, b, c, d, 0);
		return;
	}
	if (!strcasecmp(verb, "audio_bri")) {
		if (ctx->boot_fx_state != BOOT_FX_NONE) return;
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		int n = sscanf(cmd, "%*s %d %63s", &a, arg1);
		if (n >= 1) {
			int m = (n >= 2) ? parse_mode_name(arg1) : -1;
			if (m >= 17 && m <= 23) m -= 16; /* normalize breath_<color> -> static 1..7 */
			if (m < 1 || m > 7) {
				if (ctx->cur_mode >= 1 && ctx->cur_mode <= 7) m = ctx->cur_mode;
				else if (ctx->cur_mode >= 17 && ctx->cur_mode <= 23) m = ctx->cur_mode - 16;
				else if (ctx->last_active_mode >= 1 && ctx->last_active_mode <= 7) m = ctx->last_active_mode;
				else if (ctx->last_active_mode >= 17 && ctx->last_active_mode <= 23) m = ctx->last_active_mode - 16;
				else m = DEFAULT_MODE_ID;
			}
			handle_audio(ctx, a, 0, 0, 0, 0, m);
		}
		return;
	}
	if (!strcasecmp(verb, "beat")) {
		if (ctx->boot_fx_state != BOOT_FX_NONE) return;
		int n = sscanf(cmd, "%*s %d %63s", &a, arg1);
		if (n >= 1) {
			int bri = (a <= 0) ? 0 : (a <= BRI_MAX ? a : (1 + (clamp_int(a, 1, 100) * (BRI_MAX - 1)) / 100));
			int m = (n >= 2) ? parse_mode_name(arg1) : ctx->cur_mode;
			if (m <= 0) m = DEFAULT_MODE_ID;
			clear_pending_breath(ctx);
			clear_test_switch(ctx);
			ctx->audio_active = false;
			ctx->audio_breathing = false;
			led_set_mode_bri(ctx, m, bri, 1, false);
		}
		return;
	}
	if (!strcasecmp(verb, "boot_cycle")) {
		if (sscanf(cmd, "%*s %d", &a) == 1 && a > 0) {
			ctx->cfg_boot_cycle_ms = (uint64_t)clamp_int(a, BOOT_CYCLE_MS_MIN, BOOT_CYCLE_MS_MAX);
		}
		return;
	}
	if (!strcasecmp(verb, "breath_cycle")) {
		if (sscanf(cmd, "%*s %d %d", &a, &b) == 2 && a >= 1 && a <= BRI_MAX) {
			if (b <= 0) {
				ctx->cfg_breath_cycle_ms[a] = 0;
			} else {
				ctx->cfg_breath_cycle_ms[a] = (uint64_t)clamp_int(
					b, (int)k_breath_cycle_min_ms[a], (int)k_breath_cycle_max_ms[a]);
			}
		}
		return;
	}
	if (!strcasecmp(verb, "test_switch")) {
		int restore_mode = ctx->cur_mode;
		int restore_bri = ctx->cur_bri;
		load_cfg(ctx);
		if (restore_mode <= 0 || restore_mode == MODE_OFF) {
			restore_mode = (ctx->cfg_mode > 0 && ctx->cfg_mode != MODE_OFF) ? ctx->cfg_mode : DEFAULT_MODE_ID;
		}
		if (restore_bri < 1 || restore_bri > BRI_MAX) {
			restore_bri = (ctx->cfg_bri >= 1 && ctx->cfg_bri <= BRI_MAX) ? ctx->cfg_bri : DEFAULT_BRI;
		}
		int bri = restore_bri;
		uint64_t cycle = 0;
		int n = sscanf(cmd, "%*s %d %d", &a, &b);
		if (n >= 1 && a >= 1 && a <= BRI_MAX) {
			bri = a;
		}
		if (n >= 2 && b > 0) {
			cycle = (uint64_t)clamp_int(b, (int)k_breath_cycle_min_ms[bri], (int)k_breath_cycle_max_ms[bri]);
		} else {
			cycle = effective_breath_cycle_ms(ctx, bri);
		}
		ctx->pending_restore_ms = 0;
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		ctx->boot_fx_state = BOOT_FX_NONE;
		ctx->boot_preview_cycle_ms = 0;
		ctx->audio_active = false;
		ctx->audio_breathing = false;
		ctx->test_switch_bri = bri;
		ctx->test_switch_cycle_ms = cycle;
		ctx->test_switch_restore_mode = restore_mode;
		ctx->test_switch_restore_bri = restore_bri;
		led_set_mode_bri(ctx, MODE_BREATH_C, bri, 3, true);
		ctx->test_switch_step = 1;
		ctx->test_switch_next_ms = ctx->mode_start_ms + cycle;
		return;
	}
	if (!strcasecmp(verb, "test_boot")) {
		int target_mode = ctx->cur_mode;
		int target_bri = ctx->cur_bri;
		load_cfg(ctx);
		if (target_mode <= 0 || target_mode == MODE_OFF || target_mode == MODE_BREATH_W) {
			target_mode = (ctx->cfg_mode > 0 && ctx->cfg_mode != MODE_OFF) ? ctx->cfg_mode : DEFAULT_MODE_ID;
		}
		if (target_bri < 1 || target_bri > BRI_MAX) {
			target_bri = (ctx->cfg_bri >= 1 && ctx->cfg_bri <= BRI_MAX) ? ctx->cfg_bri : DEFAULT_BRI;
		}
		ctx->boot_preview_cycle_ms = 0;
		if (sscanf(cmd, "%*s %d", &a) == 1 && a > 0) {
			ctx->boot_preview_cycle_ms = (uint64_t)clamp_int(a, BOOT_CYCLE_MS_MIN, BOOT_CYCLE_MS_MAX);
		}
		ctx->pending_restore_ms = 0;
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		ctx->audio_active = false;
		ctx->audio_breathing = false;
		ctx->boot_target_mode = target_mode;
		ctx->boot_target_bri = target_bri;
		uint64_t cycle = effective_boot_cycle_ms(ctx);
		int boot_bri = boot_white_bri_for_cycle(cycle);
		led_set_mode_bri(ctx, MODE_BREATH_W, boot_bri, 3, true);
		ctx->boot_fx_state = BOOT_FX_WAIT_WHITE_TROUGH;
		ctx->boot_fx_next_ms = ctx->mode_start_ms + cycle;
		return;
	}
	if (!strcasecmp(verb, "demo")) {
		clear_pending_breath(ctx);
		clear_test_switch(ctx);
		ctx->boot_fx_state = BOOT_FX_NONE;
		ctx->boot_preview_cycle_ms = 0;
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
	chmod(SOCK_PATH, 0660);
	unlink(LEGACY_SOCK_PATH);
	if (symlink("fluxos-led.sock", LEGACY_SOCK_PATH) != 0)
		(void)0;

	led_ctx_t ctx;
	memset(&ctx, 0, sizeof(ctx));
	ctx.uart_fd = -1;
	ctx.powered = -1;
	ctx.cur_mode = -1;
	ctx.cur_bri = -1;

	boot_fx_start_or_apply(&ctx);

	struct pollfd pfd;
	pfd.fd = sfd;
	pfd.events = POLLIN;

	char buf[256];
	while (!g_quit) {
		int timeout = (ctx.boot_fx_state != BOOT_FX_NONE ||
		               ctx.pending_restore_ms != 0 ||
		               ctx.pending_breath_mode != 0 ||
		               ctx.test_switch_step != 0) ? 25 :
		              (ctx.audio_active ? 200 : 2000);
		if (ctx.boot_fx_state == BOOT_FX_WAIT_WHITE_TROUGH ||
		    ctx.boot_fx_state == BOOT_FX_FADE_IN_TARGET) {
			uint64_t now = now_ms();
			uint64_t rem = (ctx.boot_fx_next_ms > now) ? (ctx.boot_fx_next_ms - now) : 0;
			if (rem < (uint64_t)timeout) timeout = (int)rem;
		} else if (ctx.test_switch_step != 0) {
			uint64_t now = now_ms();
			uint64_t rem = (ctx.test_switch_next_ms > now) ? (ctx.test_switch_next_ms - now) : 0;
			if (rem < (uint64_t)timeout) timeout = (int)rem;
		} else if (ctx.pending_breath_mode != 0) {
			uint64_t now = now_ms();
			uint64_t rem = (ctx.pending_breath_switch_ms > now) ? (ctx.pending_breath_switch_ms - now) : 0;
			if (rem < (uint64_t)timeout) timeout = (int)rem;
		} else if (ctx.powered == 1 && !ctx.audio_active &&
		           is_single_color_breath(ctx.cur_mode) && ctx.mode_start_ms > 0) {
			uint64_t now = now_ms();
			uint64_t target = ctx.mode_start_ms + effective_breath_cycle_ms(&ctx, ctx.cur_bri);
			uint64_t rem = (target > now) ? (target - now) : 0;
			if (rem < (uint64_t)timeout) timeout = (int)rem;
		}
		int pr = poll(&pfd, 1, timeout);
		if (pr > 0 && (pfd.revents & POLLIN)) {
			ssize_t n = recv(sfd, buf, sizeof(buf) - 1, 0);
			if (n > 0) {
				buf[n] = '\0';
				handle_command(&ctx, buf);
			}
		}
		if (ctx.pending_restore_ms != 0) {
			if (is_shutting_down()) {
				ctx.pending_restore_ms = 0;
			} else if (now_ms() >= ctx.pending_restore_ms) {
				ctx.pending_restore_ms = 0;
				clear_pending_breath(&ctx);
				apply_saved(&ctx);
			}
		}
		if (ctx.boot_fx_state != BOOT_FX_NONE) {
			boot_fx_tick(&ctx);
		} else {
			if (ctx.test_switch_step != 0) {
				test_switch_tick(&ctx);
			} else if (ctx.pending_breath_mode != 0) {
				pending_breath_tick(&ctx);
			} else {
				breath_resync_tick(&ctx);
			}
			if (pr == 0 && ctx.audio_active) {
				/* Auto-restore pre-audio mode after 3s of audio silence instead of stale /data/led.conf */
				if (now_ms() - ctx.last_audio_ms >= 3000) {
					clear_pending_breath(&ctx);
					ctx.audio_active = false;
					ctx.audio_breathing = false;
					if (ctx.pre_audio_mode > 0 && ctx.pre_audio_mode != MODE_OFF) {
						int rb = clamp_int(ctx.pre_audio_bri > 0 ? ctx.pre_audio_bri : ctx.cfg_bri, 1, BRI_MAX);
						led_set_mode_bri(&ctx, ctx.pre_audio_mode, rb, 3, true);
					} else {
						apply_saved(&ctx);
					}
				}
			}
		}
	}

	if (ctx.uart_fd >= 0) close(ctx.uart_fd);
	close(sfd);
	unlink(LEGACY_SOCK_PATH);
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
		/* During early boot (before daemon finishes binding socket), wait briefly
		 * so frontend color commands update the daemon's smooth boot transition
		 * instead of bypassing it via run_direct(). Never wait during shutdown. */
		if (!is_shutting_down() && strcasecmp(argv[2], "stop") != 0 &&
		    access(BOOT_FX_DONE_PATH, F_OK) != 0) {
			for (int i = 0; i < 25; i++) {
				usleep(10000);
				if (send_to_daemon(argv[2]) == 0) return 0;
			}
		}
		return run_direct(argv[2]);
	}
	if (argc >= 3 && strcmp(argv[1], "--direct") == 0) {
		return run_direct(argv[2]);
	}

	fprintf(stderr,
		"usage:\n"
		"  baseos-ledd --daemon\n"
		"  baseos-ledd --send \"<mode|bri|rgb|audio|beat|boot_cycle|breath_cycle|test_boot|test_switch|demo|apply|restore|off|stop> ...\"\n"
		"  baseos-ledd --direct \"<cmd>\"\n");
	return 2;
}
