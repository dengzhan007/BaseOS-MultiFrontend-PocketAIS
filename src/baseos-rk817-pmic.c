/*
 * baseos-rk817-pmic -- Static RK817 PMIC helper for Pocket AIS (RK3562).
 *
 * Talks directly to the RK817 PMIC on /dev/i2c-0 (address 0x20) via Linux
 * I2C_SLAVE_FORCE + I2C_SMBUS ioctls with zero dependency on i2c-tools or
 * BusyBox i2c applets.
 *
 * Registers (Rockchip RK817):
 *   0x99  POWER_EN_SAVE0  (clear to 0x00 so reboot notifier does not auto-boot)
 *   0xa4  POWER_EN_SAVE1  (clear to 0x00)
 *   0xf4  SYS_CFG3        (bit 7 = PWRON_ON_TIME: 0=500ms, 1=100ms;
 *                          bit 0 = DEV_OFF: setting bit 0 cuts power cleanly)
 *
 * Usage:
 *   baseos-rk817-pmic [--clear-only]   Clear POWER_EN_SAVE0/1
 *   baseos-rk817-pmic --poweroff       Clear POWER_EN_SAVE0/1, sync, assert DEV_OFF
 *   baseos-rk817-pmic --short-press    Set PWRON_ON_TIME=1 (100 ms power-on hold)
 *   baseos-rk817-pmic --long-press     Set PWRON_ON_TIME=0 (500 ms power-on hold)
 *   baseos-rk817-pmic --status         Print current 0x99, 0xa4, 0xf4 values
 */

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define RK817_I2C_DEV_DEFAULT "/dev/i2c-0"
#define RK817_I2C_ADDR        0x20
#define RK817_REG_SAVE0       0x99
#define RK817_REG_SAVE1       0xa4
#define RK817_REG_SYS_CFG3    0xf4
#define RK817_DEV_OFF_BIT        0x01
#define RK817_PWRON_ON_TIME_BIT  0x80

static void log_kmsg(const char *fmt, ...) {
	char buf[256];
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	if (n <= 0) return;

	int fd = open("/dev/kmsg", O_WRONLY | O_NONBLOCK);
	if (fd >= 0) {
		ssize_t r = write(fd, buf, (size_t)((n < (int)sizeof(buf)) ? n : (int)sizeof(buf) - 1));
		(void)r;
		close(fd);
	}
}

static int smbus_read_byte_data(int fd, uint8_t reg, uint8_t *out_val) {
	union i2c_smbus_data data;
	memset(&data, 0, sizeof(data));
	struct i2c_smbus_ioctl_data args;
	args.read_write = I2C_SMBUS_READ;
	args.command = reg;
	args.size = I2C_SMBUS_BYTE_DATA;
	args.data = &data;
	if (ioctl(fd, I2C_SMBUS, &args) < 0) return -1;
	*out_val = data.byte;
	return 0;
}

static int smbus_write_byte_data(int fd, uint8_t reg, uint8_t val) {
	union i2c_smbus_data data;
	memset(&data, 0, sizeof(data));
	data.byte = val;
	struct i2c_smbus_ioctl_data args;
	args.read_write = I2C_SMBUS_WRITE;
	args.command = reg;
	args.size = I2C_SMBUS_BYTE_DATA;
	args.data = &data;
	if (ioctl(fd, I2C_SMBUS, &args) < 0) return -1;
	return 0;
}

static int open_rk817(void) {
	const char *dev = getenv("BASEOS_RK817_I2C_DEV");
	if (!dev || !*dev) dev = RK817_I2C_DEV_DEFAULT;

	int fd = open(dev, O_RDWR);
	if (fd < 0) {
		int err = errno;
		fprintf(stderr, "fluxos-rk817-pmic: open %s failed: %s\n", dev, strerror(err));
		log_kmsg("fluxos: rk817-pmic open %s failed: %s\n", dev, strerror(err));
		return -1;
	}
	if (ioctl(fd, I2C_SLAVE_FORCE, RK817_I2C_ADDR) < 0) {
		int err = errno;
		fprintf(stderr, "fluxos-rk817-pmic: I2C_SLAVE_FORCE 0x%02x failed: %s\n",
		        RK817_I2C_ADDR, strerror(err));
		log_kmsg("fluxos: rk817-pmic I2C_SLAVE_FORCE 0x%02x failed: %s\n",
		         RK817_I2C_ADDR, strerror(err));
		close(fd);
		return -1;
	}
	return fd;
}

static int set_pwron_on_time(int fd, int short_press) {
	uint8_t cur = 0;
	if (smbus_read_byte_data(fd, RK817_REG_SYS_CFG3, &cur) < 0) {
		int err = errno;
		fprintf(stderr, "fluxos-rk817-pmic: read 0xf4 failed: %s\n", strerror(err));
		log_kmsg("fluxos: rk817-pmic read 0xf4 failed: %s\n", strerror(err));
		return 1;
	}

	/* Never assert DEV_OFF (bit 0) during PWRON_ON_TIME updates, and skip
	 * writing 0xF4 when bit 7 already matches (RK817B forbids consecutive
	 * writes to SYS_CFG3). */
	uint8_t safe_cur = (uint8_t)(cur & ~RK817_DEV_OFF_BIT);
	uint8_t next = short_press
		? (uint8_t)(safe_cur | RK817_PWRON_ON_TIME_BIT)
		: (uint8_t)(safe_cur & ~RK817_PWRON_ON_TIME_BIT);

	const char *mode_str = short_press ? "100ms" : "500ms";
	if (next == safe_cur) {
		log_kmsg("fluxos: rk817-pmic pwron_on_time already %s (0xf4=0x%02x)\n",
		         mode_str, cur);
		return 0;
	}

	if (smbus_write_byte_data(fd, RK817_REG_SYS_CFG3, next) < 0) {
		int err = errno;
		fprintf(stderr, "fluxos-rk817-pmic: write 0xf4 failed: %s\n", strerror(err));
		log_kmsg("fluxos: rk817-pmic write 0xf4 failed: %s\n", strerror(err));
		return 1;
	}

	uint8_t rb = 0;
	if (smbus_read_byte_data(fd, RK817_REG_SYS_CFG3, &rb) < 0) {
		int err = errno;
		fprintf(stderr, "fluxos-rk817-pmic: verify 0xf4 failed: %s\n", strerror(err));
		log_kmsg("fluxos: rk817-pmic verify 0xf4 failed: %s\n", strerror(err));
		return 1;
	}
	if ((rb & RK817_PWRON_ON_TIME_BIT) != (next & RK817_PWRON_ON_TIME_BIT)) {
		fprintf(stderr, "fluxos-rk817-pmic: 0xf4 mismatch (wrote 0x%02x, read 0x%02x)\n",
		        next, rb);
		log_kmsg("fluxos: rk817-pmic 0xf4 mismatch (wrote 0x%02x, read 0x%02x)\n",
		         next, rb);
		return 1;
	}
	log_kmsg("fluxos: rk817-pmic set pwron_on_time=%s (0xf4: 0x%02x -> 0x%02x)\n",
	         mode_str, cur, rb);
	return 0;
}

int main(int argc, char **argv) {
	int do_poweroff = 0;
	int do_status = 0;
	int do_pwron_time = -1; /* 1 = 100ms (--short-press), 0 = 500ms (--long-press) */

	if (argc >= 2) {
		if (strcmp(argv[1], "--poweroff") == 0) {
			do_poweroff = 1;
		} else if (strcmp(argv[1], "--clear-only") == 0) {
			do_poweroff = 0;
		} else if (strcmp(argv[1], "--short-press") == 0) {
			do_pwron_time = 1;
		} else if (strcmp(argv[1], "--long-press") == 0) {
			do_pwron_time = 0;
		} else if (strcmp(argv[1], "--status") == 0) {
			do_status = 1;
		} else if (strcmp(argv[1], "-h") == 0 || strcmp(argv[1], "--help") == 0) {
			fprintf(stderr,
			        "usage: baseos-rk817-pmic [--clear-only|--poweroff|--short-press|--long-press|--status]\n");
			return 0;
		} else {
			fprintf(stderr, "baseos-rk817-pmic: unknown option: %s\n", argv[1]);
			return 2;
		}
	}

	int fd = open_rk817();
	if (fd < 0) return 1;

	if (do_status) {
		uint8_t s0 = 0, s1 = 0, cfg3 = 0;
		if (smbus_read_byte_data(fd, RK817_REG_SAVE0, &s0) < 0 ||
		    smbus_read_byte_data(fd, RK817_REG_SAVE1, &s1) < 0 ||
		    smbus_read_byte_data(fd, RK817_REG_SYS_CFG3, &cfg3) < 0) {
			int err = errno;
			fprintf(stderr, "baseos-rk817-pmic: status read failed: %s\n", strerror(err));
			close(fd);
			return 1;
		}
		printf("save0=0x%02x save1=0x%02x sys_cfg3=0x%02x pwron_on_time=%s\n",
		       s0, s1, cfg3, (cfg3 & RK817_PWRON_ON_TIME_BIT) ? "100ms" : "500ms");
		close(fd);
		return 0;
	}

	if (do_pwron_time >= 0) {
		int rc = set_pwron_on_time(fd, do_pwron_time);
		close(fd);
		return rc;
	}

	int rc = 0;
	if (smbus_write_byte_data(fd, RK817_REG_SAVE0, 0x00) < 0) {
		int err = errno;
		fprintf(stderr, "fluxos-rk817-pmic: write 0x99 failed: %s\n", strerror(err));
		log_kmsg("fluxos: rk817-pmic write 0x99 failed: %s\n", strerror(err));
		rc = 1;
	}
	if (smbus_write_byte_data(fd, RK817_REG_SAVE1, 0x00) < 0) {
		int err = errno;
		fprintf(stderr, "fluxos-rk817-pmic: write 0xa4 failed: %s\n", strerror(err));
		log_kmsg("fluxos: rk817-pmic write 0xa4 failed: %s\n", strerror(err));
		rc = 1;
	}

	if (!do_poweroff) {
		if (rc == 0) {
			log_kmsg("fluxos: rk817-pmic cleared POWER_EN_SAVE0/1\n");
		}
		close(fd);
		return rc;
	}

	sync();

	uint8_t cur = 0;
	uint8_t next = RK817_DEV_OFF_BIT;
	if (smbus_read_byte_data(fd, RK817_REG_SYS_CFG3, &cur) == 0) {
		next = (uint8_t)(cur | RK817_DEV_OFF_BIT);
	}
	log_kmsg("fluxos: rk817-pmic asserting DEV_OFF (0xf4: 0x%02x -> 0x%02x)\n", cur, next);
	if (smbus_write_byte_data(fd, RK817_REG_SYS_CFG3, next) < 0) {
		int err = errno;
		fprintf(stderr, "fluxos-rk817-pmic: write 0xf4 failed: %s\n", strerror(err));
		log_kmsg("fluxos: rk817-pmic write 0xf4 failed: %s\n", strerror(err));
		rc = 1;
	}
	sync();
	close(fd);
	return rc;
}
