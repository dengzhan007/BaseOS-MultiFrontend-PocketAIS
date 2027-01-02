/*
 * fluxos-input-wait -- minimal static evdev/GPIO helper for FluxOS.
 *
 * Replaces the retired framebuffer control center for the only two runtime
 * input checks still needed by USB Mass Storage mode:
 *   fluxos-input-wait --home-held      exit 0 if HOME (BTN_HOME / BTN_MODE) is held
 *   fluxos-input-wait --wait-usb-exit  block until USB unplug or BACK held >=1.5s
 */
#define _DEFAULT_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define MAX_INPUTS 24
#define PATH_CAP 320

#ifndef BTN_POCKET_AIS_BACK
#define BTN_POCKET_AIS_BACK 0x2c0
#endif

static int bit_set(const unsigned long *bits, int n)
{
    return (bits[n / (8 * (int)sizeof(unsigned long))] >>
            (n % (8 * (int)sizeof(unsigned long)))) & 1UL;
}

static int is_back_key(int code)
{
    return code == BTN_POCKET_AIS_BACK || code == KEY_BACK;
}

/*
 * Read raw hardware GPIO input level from /sys/kernel/debug/gpio.
 * rk3562-joystick configures GPIO buttons as edge-triggered IRQs, so a button
 * already held before kernel probe produces no falling edge and stays 0 in
 * evdev EVIOCGKEY until released and re-pressed.
 */
static int debugfs_gpio_held(const char *label)
{
    FILE *fp = fopen("/sys/kernel/debug/gpio", "r");
    if (!fp) return 0;

    size_t want_len = strlen(label);
    char line[256];
    int held = 0;

    while (!held && fgets(line, sizeof(line), fp)) {
        char *bar = strchr(line, '|');
        char *rparen = bar ? strchr(bar + 1, ')') : NULL;
        if (!bar || !rparen) continue;

        const char *lstart = bar + 1;
        while (lstart < rparen && isspace((unsigned char)*lstart)) lstart++;
        const char *lend = rparen;
        while (lend > lstart && isspace((unsigned char)lend[-1])) lend--;
        if ((size_t)(lend - lstart) != want_len ||
            memcmp(lstart, label, want_len) != 0)
            continue;

        char dir[16] = "", level[16] = "";
        if (sscanf(rparen + 1, " %15s %15s", dir, level) != 2) continue;
        if (strcmp(dir, "in") != 0) continue;

        int active_low = strstr(rparen + 1, "ACTIVE LOW") != NULL;
        if (active_low ? (strcmp(level, "lo") == 0) : (strcmp(level, "hi") == 0))
            held = 1;
    }

    fclose(fp);
    return held;
}

static int evdev_key_held(int watch_code, int max_wait_ms)
{
    int fds[MAX_INPUTS];
    unsigned long dev_keybits[MAX_INPUTS][(KEY_MAX + 8 * sizeof(unsigned long)) /
                                          (8 * sizeof(unsigned long))];
    int nfds = 0;

    DIR *dir = opendir("/dev/input");
    if (!dir) return 0;

    struct dirent *de;
    while ((de = readdir(dir)) != NULL && nfds < MAX_INPUTS) {
        char path[PATH_CAP];
        if (strncmp(de->d_name, "event", 5) != 0) continue;
        if (snprintf(path, sizeof(path), "/dev/input/%s", de->d_name) >= (int)sizeof(path))
            continue;
        int fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;

        memset(dev_keybits[nfds], 0, sizeof(dev_keybits[nfds]));
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(dev_keybits[nfds])),
                  dev_keybits[nfds]) >= 0 &&
            bit_set(dev_keybits[nfds], watch_code)) {
            fds[nfds++] = fd;
        } else {
            close(fd);
        }
    }
    closedir(dir);

    if (nfds == 0) return 0;

    int held = 0;
    int waited_ms = 0;
    for (;;) {
        for (int f = 0; f < nfds && !held; ++f) {
            struct input_event ev;
            while (read(fds[f], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                if (ev.type == EV_KEY && ev.value != 0 && (int)ev.code == watch_code) {
                    held = 1;
                    break;
                }
            }
            if (held) break;

            unsigned long state[(KEY_MAX + 8 * sizeof(unsigned long)) /
                                (8 * sizeof(unsigned long))];
            memset(state, 0, sizeof(state));
            if (ioctl(fds[f], EVIOCGKEY(sizeof(state)), state) >= 0 &&
                bit_set(state, watch_code)) {
                held = 1;
                break;
            }
        }
        if (held || waited_ms >= max_wait_ms) break;
        usleep(15000);
        waited_ms += 15;
    }

    for (int f = 0; f < nfds; ++f) close(fds[f]);
    return held;
}

static int home_key_held(void)
{
    if (debugfs_gpio_held("BTN_HOME"))
        return 1;
    return evdev_key_held(BTN_MODE, 90);
}

static int read_sysfs_line(const char *path, char *buf, size_t len)
{
    FILE *fp = fopen(path, "r");
    if (!fp) return 0;
    if (!fgets(buf, (int)len, fp)) {
        fclose(fp);
        return 0;
    }
    fclose(fp);
    size_t n = strlen(buf);
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
        buf[--n] = '\0';
    return 1;
}

static int usb_udc_state(void)
{
    DIR *dir = opendir("/sys/class/udc");
    struct dirent *de;
    int result = -1;
    if (!dir) return -1;
    while ((de = readdir(dir)) != NULL) {
        char path[PATH_CAP], buf[64];
        if (de->d_name[0] == '.') continue;
        if (snprintf(path, sizeof(path), "/sys/class/udc/%s/state", de->d_name) >= (int)sizeof(path))
            continue;
        if (!read_sysfs_line(path, buf, sizeof(buf))) continue;
        if (strcmp(buf, "configured") == 0 || strcmp(buf, "addressed") == 0) {
            result = 1;
            break;
        }
        if (strcmp(buf, "not attached") == 0)
            result = 0;
    }
    closedir(dir);
    return result;
}

static int usb_vbus_online(void)
{
    DIR *dir = opendir("/sys/class/power_supply");
    struct dirent *de;
    int result = -1;
    if (!dir) return -1;
    while ((de = readdir(dir)) != NULL) {
        char path[PATH_CAP], buf[32];
        if (de->d_name[0] == '.') continue;
        if (!strstr(de->d_name, "usb") && !strstr(de->d_name, "USB") &&
            !strstr(de->d_name, "ac") && strcmp(de->d_name, "rk817-charger") != 0)
            continue;
        if (snprintf(path, sizeof(path), "/sys/class/power_supply/%s/online", de->d_name) >= (int)sizeof(path))
            continue;
        if (!read_sysfs_line(path, buf, sizeof(buf))) continue;
        if (strcmp(buf, "1") == 0) {
            result = 1;
            break;
        }
        if (strcmp(buf, "0") == 0)
            result = 0;
    }
    closedir(dir);
    return result;
}

static int wait_usb_exit(void)
{
    struct pollfd pfds[MAX_INPUTS];
    int nfds = 0;
    DIR *dir = opendir("/dev/input");
    struct dirent *de;

    if (dir) {
        while ((de = readdir(dir)) != NULL && nfds < MAX_INPUTS) {
            char path[PATH_CAP];
            unsigned long evbits[1] = {0};
            int fd;
            if (strncmp(de->d_name, "event", 5) != 0) continue;
            if (snprintf(path, sizeof(path), "/dev/input/%s", de->d_name) >= (int)sizeof(path))
                continue;
            fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
            if (fd < 0) continue;
            if (ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) < 0 ||
                !bit_set(evbits, EV_KEY)) {
                close(fd);
                continue;
            }
            pfds[nfds].fd = fd;
            pfds[nfds].events = POLLIN;
            pfds[nfds].revents = 0;
            nfds++;
        }
        closedir(dir);
    }

    struct timespec ts_start, ts_now;
    clock_gettime(CLOCK_MONOTONIC, &ts_start);
    int was_connected = 0;
    int unplug_ticks = 0;
    long last_check_ms = -500;
    int back_down = 0;
    long back_down_ms = 0;

    for (;;) {
        if (nfds > 0) {
            int ret = poll(pfds, (nfds_t)nfds, 200);
            clock_gettime(CLOCK_MONOTONIC, &ts_now);
            long elapsed_ms = (ts_now.tv_sec - ts_start.tv_sec) * 1000L +
                              (ts_now.tv_nsec - ts_start.tv_nsec) / 1000000L;
            if (ret > 0) {
                for (int i = 0; i < nfds; i++) {
                    struct input_event ev;
                    if (!(pfds[i].revents & POLLIN)) continue;
                    while (read(pfds[i].fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                        if (ev.type == EV_KEY && is_back_key((int)ev.code)) {
                            if (ev.value == 1 && elapsed_ms >= 1000) {
                                back_down = 1;
                                back_down_ms = elapsed_ms;
                            } else if (ev.value == 0) {
                                back_down = 0;
                            }
                        }
                    }
                }
            }
            if (back_down && (elapsed_ms - back_down_ms >= 1500))
                break;
        } else {
            usleep(200000);
            clock_gettime(CLOCK_MONOTONIC, &ts_now);
        }

        long elapsed_ms = (ts_now.tv_sec - ts_start.tv_sec) * 1000L +
                          (ts_now.tv_nsec - ts_start.tv_nsec) / 1000000L;
        if (elapsed_ms - last_check_ms >= 500) {
            last_check_ms = elapsed_ms;
            int udc = usb_udc_state();
            int vbus = usb_vbus_online();
            if (udc == 1 || vbus == 1) {
                was_connected = 1;
                unplug_ticks = 0;
            } else if (was_connected && udc == 0 && vbus == 0) {
                unplug_ticks++;
                if (unplug_ticks >= 2) break;
            } else {
                unplug_ticks = 0;
            }
        }
    }

    for (int i = 0; i < nfds; i++) close(pfds[i].fd);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--home-held") == 0)
        return home_key_held() ? 0 : 1;
    if (argc == 2 && strcmp(argv[1], "--wait-usb-exit") == 0)
        return wait_usb_exit();
    fprintf(stderr, "usage: %s [--home-held|--wait-usb-exit]\n", argv[0]);
    return 2;
}
