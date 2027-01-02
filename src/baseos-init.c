/* Static C early-init for FluxOS on Pocket AIS (RK3562).
 * Replaces /etc/init.d/rcS shell script to eliminate ~30+ fork/exec calls
 * on the critical boot path before the frontend's first frame.
 *
 * Also supports `--self-test` for offline CI verification of superblock
 * filesystem detection, cmdline parsing, .aisupd scanning, and fast
 * baseos.conf parsing.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/loop.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/swap.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void kmsg_log(const char *msg)
{
	int fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
	if (fd < 0)
		return;
	size_t len = strlen(msg);
	if (len > 0) {
		ssize_t r1 = write(fd, msg, len);
		ssize_t r2 = write(fd, "\n", 1);
		(void)r1;
		(void)r2;
	}
	close(fd);
}

static const char *resolve_tf_part(const char *partname, const char *fallback,
				   char *out, size_t out_sz);

static int write_sysfs(const char *path, const char *text)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	size_t len = strlen(text);
	ssize_t n = write(fd, text, len);
	close(fd);
	return (n == (ssize_t)len) ? 0 : -1;
}

static int write_new_file(const char *path, const char *text, mode_t mode)
{
	int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
	if (fd < 0)
		return -1;
	size_t len = strlen(text);
	ssize_t n = (len > 0) ? write(fd, text, len) : 0;
	close(fd);
	return (n == (ssize_t)len) ? 0 : -1;
}

static int copy_file_mode(const char *src, const char *dst, mode_t mode)
{
	int in_fd = open(src, O_RDONLY | O_CLOEXEC);
	if (in_fd < 0)
		return -1;
	int out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, mode);
	if (out_fd < 0) {
		close(in_fd);
		return -1;
	}
	char buf[4096];
	int rc = 0;
	for (;;) {
		ssize_t n = read(in_fd, buf, sizeof(buf));
		if (n < 0) {
			if (errno == EINTR)
				continue;
			rc = -1;
			break;
		}
		if (n == 0)
			break;
		ssize_t off = 0;
		while (off < n) {
			ssize_t w = write(out_fd, buf + off, (size_t)(n - off));
			if (w < 0) {
				if (errno == EINTR)
					continue;
				rc = -1;
				break;
			}
			off += w;
		}
		if (rc != 0)
			break;
	}
	close(in_fd);
	if (fchmod(out_fd, mode) != 0)
		rc = -1;
	close(out_fd);
	return rc;
}

static ssize_t read_trimmed_file(const char *path, char *buf, size_t cap)
{
	if (cap == 0)
		return -1;
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return -1;
	ssize_t n = read(fd, buf, cap - 1);
	close(fd);
	if (n < 0)
		return -1;
	buf[n] = '\0';
	while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' ||
			 buf[n - 1] == ' ' || buf[n - 1] == '\t')) {
		buf[--n] = '\0';
	}
	return n;
}

static bool file_nonempty(const char *path)
{
	struct stat st;
	return stat(path, &st) == 0 && st.st_size > 0;
}

static bool is_mountpoint(const char *path)
{
	struct stat st, pst;
	char parent[256];
	if (stat(path, &st) != 0)
		return false;
	int n = snprintf(parent, sizeof(parent), "%s/..", path);
	if (n <= 0 || (size_t)n >= sizeof(parent))
		return false;
	if (stat(parent, &pst) != 0)
		return false;
	return st.st_dev != pst.st_dev || st.st_ino == pst.st_ino;
}

static bool devtmpfs_mounted(void)
{
	char buf[8192];
	int fd = open("/proc/mounts", O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return false;
	ssize_t n = read(fd, buf, sizeof(buf) - 1);
	close(fd);
	if (n <= 0)
		return false;
	buf[n] = '\0';
	return strstr(buf, " /dev devtmpfs ") != NULL;
}

static void ensure_dir(const char *path, mode_t mode)
{
	if (mkdir(path, mode) != 0 && errno != EEXIST)
		(void)0;
}

static pid_t spawn_cmd_async(const char *const argv[], bool redirect_kmsg)
{
	if (!argv || !argv[0] || access(argv[0], X_OK) != 0)
		return -1;
	pid_t pid = fork();
	if (pid < 0)
		return -1;
	if (pid == 0) {
		int in_fd = open("/dev/null", O_RDONLY);
		if (in_fd >= 0) {
			dup2(in_fd, STDIN_FILENO);
			if (in_fd > STDERR_FILENO)
				close(in_fd);
		}
		int out_fd = open(redirect_kmsg ? "/dev/kmsg" : "/dev/null", O_WRONLY);
		if (out_fd < 0 && redirect_kmsg)
			out_fd = open("/dev/null", O_WRONLY);
		if (out_fd >= 0) {
			dup2(out_fd, STDOUT_FILENO);
			dup2(out_fd, STDERR_FILENO);
			if (out_fd > STDERR_FILENO)
				close(out_fd);
		}
		execv(argv[0], (char *const *)argv);
		_exit(127);
	}
	return pid;
}

static int run_cmd(const char *const argv[], bool redirect_kmsg, bool wait_child)
{
	pid_t pid = spawn_cmd_async(argv, redirect_kmsg);
	if (pid < 0)
		return -1;
	if (!wait_child)
		return 0;
	int status = 0;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR)
			return -1;
	}
	if (WIFEXITED(status))
		return WEXITSTATUS(status);
	return -1;
}

static int run_cmd_capture(const char *const argv[], char *out, size_t cap)
{
	if (!argv || !argv[0] || access(argv[0], X_OK) != 0 || cap == 0)
		return -1;
	int pipefd[2];
	if (pipe(pipefd) != 0)
		return -1;
	pid_t pid = fork();
	if (pid < 0) {
		close(pipefd[0]);
		close(pipefd[1]);
		return -1;
	}
	if (pid == 0) {
		close(pipefd[0]);
		int null_fd = open("/dev/null", O_RDWR);
		if (null_fd >= 0) {
			dup2(null_fd, STDIN_FILENO);
			dup2(null_fd, STDERR_FILENO);
			if (null_fd > STDERR_FILENO)
				close(null_fd);
		}
		dup2(pipefd[1], STDOUT_FILENO);
		if (pipefd[1] > STDERR_FILENO)
			close(pipefd[1]);
		execv(argv[0], (char *const *)argv);
		_exit(127);
	}
	close(pipefd[1]);
	size_t total = 0;
	while (total + 1 < cap) {
		ssize_t n = read(pipefd[0], out + total, cap - 1 - total);
		if (n <= 0)
			break;
		total += (size_t)n;
	}
	close(pipefd[0]);
	out[total] = '\0';
	while (total > 0 && (out[total - 1] == '\n' || out[total - 1] == '\r'))
		out[--total] = '\0';
	int status = 0;
	while (waitpid(pid, &status, 0) < 0) {
		if (errno != EINTR)
			return -1;
	}
	return (WIFEXITED(status)) ? WEXITSTATUS(status) : -1;
}

static void spawn_readahead(const char *path, size_t max_bytes)
{
	pid_t pid = fork();
	if (pid != 0)
		return;
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		_exit(0);
	static unsigned char buf[262144];
	size_t remaining = max_bytes;
	while (remaining > 0) {
		size_t chunk = remaining < sizeof(buf) ? remaining : sizeof(buf);
		ssize_t n = read(fd, buf, chunk);
		if (n <= 0)
			break;
		remaining -= (size_t)n;
	}
	close(fd);
	_exit(0);
}

static bool mount_squashfs_loop(const char *img_path, const char *target)
{
	int img_fd = open(img_path, O_RDONLY | O_CLOEXEC);
	if (img_fd < 0)
		return false;

	bool ok = false;
	int ctl_fd = open("/dev/loop-control", O_RDWR | O_CLOEXEC);
	if (ctl_fd >= 0) {
		int loop_num = ioctl(ctl_fd, LOOP_CTL_GET_FREE);
		close(ctl_fd);
		if (loop_num >= 0) {
			char loop_dev[64];
			snprintf(loop_dev, sizeof(loop_dev), "/dev/loop%d", loop_num);
			int loop_fd = open(loop_dev, O_RDONLY | O_CLOEXEC);
			if (loop_fd >= 0) {
				if (ioctl(loop_fd, LOOP_SET_FD, img_fd) == 0) {
					/* Skip redundant LOOP_SET_STATUS64: img_fd is O_RDONLY and
					 * /usr/lib stays mounted until poweroff (saves ~50-60 ms). */
					if (mount(loop_dev, target, "squashfs",
						  MS_RDONLY | MS_NODEV | MS_NOSUID, NULL) == 0) {
						ok = true;
					} else {
						ioctl(loop_fd, LOOP_CLR_FD, 0);
					}
				}
				close(loop_fd);
			}
		}
	}
	close(img_fd);

	if (ok)
		return true;

	/* Fallback to BusyBox mount -o loop if loop-control is unavailable. */
	const char *const argv[] = {
		"/bin/mount", "-t", "squashfs", "-o", "loop,ro,nodev,nosuid",
		img_path, target, NULL
	};
	return run_cmd(argv, false, true) == 0;
}

static const char *detect_fs_type_buf(const unsigned char *buf, size_t n)
{
	if (n >= 11 && memcmp(buf + 3, "EXFAT   ", 8) == 0)
		return "exfat";
	if (n >= 1082 && buf[1080] == 0x53 && buf[1081] == 0xEF)
		return "ext4";
	if (n >= 512 && buf[510] == 0x55 && buf[511] == 0xAA) {
		if (memcmp(buf + 82, "FAT32", 5) == 0 ||
		    memcmp(buf + 54, "FAT", 3) == 0 ||
		    buf[0] == 0xEB || buf[0] == 0xE9) {
			return "vfat";
		}
	}
	return NULL;
}

static const char *detect_fs_type(const char *dev_path)
{
	int fd = open(dev_path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return NULL;
	unsigned char buf[2048];
	size_t total = 0;
	while (total < sizeof(buf)) {
		ssize_t n = read(fd, buf + total, sizeof(buf) - total);
		if (n <= 0)
			break;
		total += (size_t)n;
	}
	close(fd);
	return detect_fs_type_buf(buf, total);
}

static bool cmdline_has_token(const char *cmdline, const char *token)
{
	size_t tlen = strlen(token);
	const char *p = cmdline;
	while (*p) {
		while (*p == ' ' || *p == '\t')
			p++;
		const char *start = p;
		while (*p && *p != ' ' && *p != '\t')
			p++;
		if ((size_t)(p - start) == tlen && memcmp(start, token, tlen) == 0)
			return true;
	}
	return false;
}

static bool cmdline_has_prefix(const char *cmdline, const char *prefix)
{
	size_t plen = strlen(prefix);
	const char *p = cmdline;
	while (*p) {
		while (*p == ' ' || *p == '\t')
			p++;
		const char *start = p;
		while (*p && *p != ' ' && *p != '\t')
			p++;
		if ((size_t)(p - start) >= plen && memcmp(start, prefix, plen) == 0)
			return true;
	}
	return false;
}

static bool has_aisupd_file(const char *dir_path)
{
	DIR *d = opendir(dir_path);
	if (!d)
		return false;
	bool found = false;
	struct dirent *de;
	while ((de = readdir(d)) != NULL) {
		const char *name = de->d_name;
		size_t len = strlen(name);
		if (len <= 7 || strcmp(name + len - 7, ".aisupd") != 0)
			continue;
		char full[512];
		int n = snprintf(full, sizeof(full), "%s/%s", dir_path, name);
		if (n > 0 && (size_t)n < sizeof(full)) {
			struct stat st;
			if (stat(full, &st) == 0 && S_ISREG(st.st_mode)) {
				found = true;
				break;
			}
		}
	}
	closedir(d);
	return found;
}

/* --- Inline fast baseos-config (--defer-shadow) to avoid shell fork/exec --- */

static bool valid_hostname(const char *s)
{
	size_t len = strlen(s);
	if (len == 0 || len > 63 || s[0] == '-' || s[len - 1] == '-')
		return false;
	for (size_t i = 0; i < len; i++) {
		unsigned char c = (unsigned char)s[i];
		if (!isalnum(c) && c != '-')
			return false;
	}
	return true;
}

/* Legacy multi-frontend keys (frontend_id / selector_key) are silently ignored in single-OS FluxOS. */

static char *trim_ws_inplace(char *s)
{
	while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')
		s++;
	size_t len = strlen(s);
	while (len > 0 && (s[len - 1] == ' ' || s[len - 1] == '\t' ||
			   s[len - 1] == '\r' || s[len - 1] == '\n')) {
		s[--len] = '\0';
	}
	return s;
}

static bool resolve_short_press_power(const char *flag_path, const char *run_conf_path)
{
	char buf[64];
	if (flag_path && read_trimmed_file(flag_path, buf, sizeof(buf)) > 0) {
		if (strcmp(buf, "1") == 0 || strcmp(buf, "true") == 0)
			return true;
		if (strcmp(buf, "0") == 0 || strcmp(buf, "false") == 0)
			return false;
	}
	if (run_conf_path) {
		FILE *f = fopen(run_conf_path, "r");
		if (f) {
			char line[256];
			while (fgets(line, sizeof(line), f)) {
				char *p = trim_ws_inplace(line);
				if (strcmp(p, "short_press_power=false") == 0) {
					fclose(f);
					return false;
				}
				if (strcmp(p, "short_press_power=true") == 0) {
					fclose(f);
					return true;
				}
			}
			fclose(f);
		}
	}
	return true;
}

static void apply_baseos_config_fast_to(const char *cfg_path,
					const char *release_path,
					const char *shadow_default,
					const char *run_dir,
					bool call_sethostname)
{
	char default_name[64] = "baseos";
	FILE *rf = release_path ? fopen(release_path, "r") : NULL;
	if (rf) {
		char line[256];
		while (fgets(line, sizeof(line), rf)) {
			if (strncmp(line, "FLUXOS_TARGET=", 14) == 0 ||
			    strncmp(line, "BASEOS_TARGET=", 14) == 0) {
				char *val = trim_ws_inplace(line + 14);
				char lower[64];
				size_t n = strlen(val);
				if (n < sizeof(lower)) {
					for (size_t i = 0; i < n; i++)
						lower[i] = (char)tolower((unsigned char)val[i]);
					lower[n] = '\0';
					if (valid_hostname(lower))
						snprintf(default_name, sizeof(default_name), "%s", lower);
				}
				break;
			}
		}
		fclose(rf);
	}

	char name[64];
	snprintf(name, sizeof(name), "%s", default_name);
	bool mdns = true;
	bool headphone_pop_fix = false;
	bool short_press_power = true;

	if (cfg_path && strcmp(cfg_path, "/dev/null") != 0) {
		FILE *cf = fopen(cfg_path, "r");
		if (cf) {
			char line[1024];
			while (fgets(line, sizeof(line), cf)) {
				char *p = trim_ws_inplace(line);
				if (*p == '\0' || *p == '#')
					continue;
				char *eq = strchr(p, '=');
				if (!eq)
					continue;
				*eq = '\0';
				char *key = trim_ws_inplace(p);
				char *val = eq + 1;
				if (strcmp(key, "ssh_password") != 0) {
					char *hash = strchr(val, '#');
					if (hash)
						*hash = '\0';
				}
				val = trim_ws_inplace(val);

				if (strcmp(key, "hostname") == 0) {
					snprintf(name, sizeof(name), "%s", default_name);
					if (valid_hostname(val))
						snprintf(name, sizeof(name), "%s", val);
				} else if (strcmp(key, "headphone_pop_fix") == 0) {
					headphone_pop_fix = (strcmp(val, "true") == 0);
				} else if (strcmp(key, "short_press_power") == 0) {
					short_press_power = (strcmp(val, "false") != 0 && strcmp(val, "0") != 0);
				} else if (strcmp(key, "mdns") == 0) {
					mdns = (strcmp(val, "false") != 0);
				}
			}
			fclose(cf);
		}
	}

	ensure_dir(run_dir, 0755);

	char shadow_dst[512], shadow_tmp[512];
	snprintf(shadow_dst, sizeof(shadow_dst), "%s/shadow", run_dir);
	snprintf(shadow_tmp, sizeof(shadow_tmp), "%s/shadow.tmp", run_dir);
	if (access(shadow_dst, F_OK) != 0 && shadow_default && access(shadow_default, R_OK) == 0) {
		if (copy_file_mode(shadow_default, shadow_tmp, 0600) == 0) {
			if (rename(shadow_tmp, shadow_dst) != 0)
				unlink(shadow_tmp);
		} else {
			unlink(shadow_tmp);
		}
	}

	char path[512], content[512];
	snprintf(path, sizeof(path), "%s/hostname", run_dir);
	snprintf(content, sizeof(content), "%s\n", name);
	write_new_file(path, content, 0644);

	snprintf(path, sizeof(path), "%s/hosts", run_dir);
	snprintf(content, sizeof(content), "127.0.0.1 localhost %s\n::1 localhost\n", name);
	write_new_file(path, content, 0644);

	snprintf(path, sizeof(path), "%s/fluxos.conf", run_dir);
	snprintf(content, sizeof(content),
		 "hostname=%s\nmdns=%s\nheadphone_pop_fix=%s\nshort_press_power=%s\n",
		 name, mdns ? "true" : "false",
		 headphone_pop_fix ? "true" : "false",
		 short_press_power ? "true" : "false");
	write_new_file(path, content, 0644);

	char part_buf[64];
	const char *target = "/dev/null";
	if (cfg_path) {
		if (strcmp(cfg_path, "/mnt/system/baseos.conf") == 0 ||
		    strcmp(cfg_path, "/mnt/system/fluxos.conf") == 0)
			target = resolve_tf_part("FLUXOS", "/dev/mmcblk1p4",
						 part_buf, sizeof(part_buf));
		else
			target = cfg_path;
	}
	snprintf(path, sizeof(path), "%s/fluxos-config-target", run_dir);
	snprintf(content, sizeof(content), "%s\n", target);
	write_new_file(path, content, 0644);

	if (call_sethostname) {
		if (sethostname(name, strlen(name)) != 0)
			(void)0;
	}
}

/* Resolve a TF-card (mmcblk1) partition by GPT PARTNAME via sysfs uevent.
 * Strictly scans only mmcblk1p* entries (never mmcblk0* internal eMMC) and
 * falls back to `fallback` if PARTNAME is absent. */
static const char *resolve_tf_part_in(const char *sys_block,
				      const char *partname,
				      const char *fallback,
				      char *out, size_t out_sz)
{
	if (!out || out_sz < 16)
		return fallback;
	DIR *d = opendir(sys_block);
	if (d) {
		struct dirent *de;
		while ((de = readdir(d)) != NULL) {
			if (strncmp(de->d_name, "mmcblk1p", 8) != 0 ||
			    strlen(de->d_name) >= 24)
				continue;
			char uevent_path[512];
			int un = snprintf(uevent_path, sizeof(uevent_path),
					  "%s/%.24s/uevent", sys_block, de->d_name);
			if (un <= 0 || (size_t)un >= sizeof(uevent_path))
				continue;
			FILE *fp = fopen(uevent_path, "r");
			if (!fp)
				continue;
			char line[256];
			bool matched = false;
			while (fgets(line, sizeof(line), fp)) {
				if (strncmp(line, "PARTNAME=", 9) == 0) {
					size_t l = strlen(line);
					while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r'))
						line[--l] = '\0';
					if (strcmp(line + 9, partname) == 0 ||
					    ((strcmp(partname, "FLUXOS") == 0 || strcmp(partname, "FLUXOS-AIS") == 0 || strcmp(partname, "BASEOS-AIS") == 0) &&
					     (strcmp(line + 9, "FLUXOS") == 0 || strcmp(line + 9, "FLUXOS-AIS") == 0 || strcmp(line + 9, "BASEOS-AIS") == 0)) ||
					    ((strcmp(partname, "FLUXOS_BOOT") == 0 || strcmp(partname, "BASEOS_BOOT") == 0) &&
					     (strcmp(line + 9, "FLUXOS_BOOT") == 0 || strcmp(line + 9, "BASEOS_BOOT") == 0))) {
						matched = true;
						break;
					}
				}
			}
			fclose(fp);
			if (matched) {
				int dn = snprintf(out, out_sz, "/dev/%.24s", de->d_name);
				if (dn > 0 && (size_t)dn < out_sz) {
					closedir(d);
					return out;
				}
			}
		}
		closedir(d);
	}
	snprintf(out, out_sz, "%s", fallback);
	return out;
}

static const char *resolve_tf_part(const char *partname, const char *fallback,
				   char *out, size_t out_sz)
{
	return resolve_tf_part_in("/sys/class/block", partname, fallback, out, out_sz);
}

/* Idempotently migrate a legacy baseos directory to its FluxOS path.
 * When symlink_target is non-NULL (e.g. ext4 /data), creates a compat symlink
 * old_path -> symlink_target so Bridge #1 legacy readers continue to work. */
static void migrate_legacy_dir(const char *old_path, const char *new_path,
			       const char *symlink_target, bool remount_data_rw)
{
	struct stat old_st, new_st;
	bool old_is_dir = (lstat(old_path, &old_st) == 0 && S_ISDIR(old_st.st_mode));
	bool old_is_link = (lstat(old_path, &old_st) == 0 && S_ISLNK(old_st.st_mode));
	bool new_exists = (lstat(new_path, &new_st) == 0);

	if (old_is_dir && !new_exists) {
		if (remount_data_rw)
			(void)mount(NULL, "/data", NULL, MS_REMOUNT | MS_NOATIME, NULL);
		if (rename(old_path, new_path) == 0 && symlink_target) {
			if (symlink(symlink_target, old_path) != 0)
				(void)0;
		}
	} else if (symlink_target && new_exists && !old_is_dir && !old_is_link) {
		if (remount_data_rw)
			(void)mount(NULL, "/data", NULL, MS_REMOUNT | MS_NOATIME, NULL);
		if (symlink(symlink_target, old_path) != 0)
			(void)0;
	}
}

static void mount_tf_p4(void)
{
	ensure_dir("/mnt/sdcard", 0755);
	if (!is_mountpoint("/mnt/sdcard")) {
		char data_part[64];
		const char *resolved = resolve_tf_part("FLUXOS", "/dev/mmcblk1p4",
						       data_part, sizeof(data_part));
		const char *candidates[] = {
			resolved,
			"/dev/disk/by-label/FLUXOS",
			"/dev/disk/by-label/FLUXOS-AIS",
			"/dev/disk/by-label/BASEOS-AIS",
			"/dev/mmcblk1p4",
			NULL
		};
		for (int i = 0; candidates[i] != NULL; i++) {
			const char *dev = candidates[i];
			struct stat st;
			if (stat(dev, &st) != 0 || !S_ISBLK(st.st_mode))
				continue;
			const char *fs = detect_fs_type(dev);
			if (fs && strcmp(fs, "vfat") == 0) {
				if (mount(dev, "/mnt/sdcard", "vfat", MS_NOATIME,
					  "utf8,shortname=mixed") == 0)
					break;
			} else if (fs && strcmp(fs, "exfat") == 0) {
				if (mount(dev, "/mnt/sdcard", "exfat", MS_NOATIME, NULL) == 0) {
					spawn_readahead(dev, 2u * 1024u * 1024u);
					break;
				}
			} else if (fs && strcmp(fs, "ext4") == 0) {
				if (mount(dev, "/mnt/sdcard", "ext4", MS_NOATIME, NULL) == 0)
					break;
			}
			/* Fallback if superblock magic was unrecognized or direct mount failed. */
			if (mount(dev, "/mnt/sdcard", "vfat", MS_NOATIME,
				  "utf8,shortname=mixed") == 0)
				break;
			if (mount(dev, "/mnt/sdcard", "exfat", MS_NOATIME, NULL) == 0) {
				spawn_readahead(dev, 2u * 1024u * 1024u);
				break;
			}
			if (mount(dev, "/mnt/sdcard", "ext4", MS_NOATIME, NULL) == 0)
				break;
			const char *const m_argv[] = {
				"/bin/mount", "-t", "auto", "-o", "rw,noatime",
				dev, "/mnt/sdcard", NULL
			};
			if (run_cmd(m_argv, false, true) == 0)
				break;
		}
	}

	if (is_mountpoint("/mnt/sdcard")) {
		write_new_file("/run/sdcard-mounted", "1\n", 0644);
	} else {
		kmsg_log("fluxos: ERROR failed to mount TF card data partition (p4) — check FAT32/exFAT format");
		const char *const splash_argv[] = {
			"/usr/bin/fluxos-splash", "--important", "0",
			"SD CARD ERROR: CHECK FAT32/exFAT", NULL
		};
		run_cmd(splash_argv, false, true);
	}

	char linkbuf[128];
	ssize_t lr = readlink("/mnt/SDCARD", linkbuf, sizeof(linkbuf) - 1);
	if (lr < 0 || (linkbuf[lr] = '\0', strcmp(linkbuf, "/mnt/sdcard") != 0)) {
		unlink("/mnt/SDCARD");
		if (symlink("/mnt/sdcard", "/mnt/SDCARD") != 0)
			(void)0;
	}
}

static void spawn_hw_prep(void)
{
	/* Only audio routing runs pre-first-frame so BIOS boot animation has
	 * sound immediately; PMIC poweroff-prep and fan policy are deferred
	 * until after /run/boot-first-frame in spawn_deferred_services(). */
	pid_t pid = fork();
	if (pid != 0)
		return;
	const char *const audio_argv[] = {
		"/usr/sbin/fluxos-rk817-audio", "apply", NULL
	};
	run_cmd(audio_argv, false, true);
	_exit(0);
}

static void spawn_deferred_services(void)
{
	pid_t pid = fork();
	if (pid != 0)
		return;

	/* Wait for FluxUI /run/boot-first-frame (fallback: 4.0 s after frontend
	 * exec so deferred services never contend with dlopen/GLES/crossfade I/O
	 * before the first UI frame is presented; max 6.0 s). */
	int exec_seen = 0;
	for (int fw = 0; fw < 60; fw++) {
		if (file_nonempty("/run/boot-first-frame"))
			break;
		if (file_nonempty("/run/boot-frontend-exec")) {
			exec_seen++;
			if (exec_seen >= 40)
				break;
		}
		struct timespec ts = { .tv_sec = 0, .tv_nsec = 100000000L };
		nanosleep(&ts, NULL);
	}

	/* Deferred hardware housekeeping (moved out of pre-first-frame spawn_hw_prep). */
	const char *const fan_argv[] = {
		"/usr/sbin/fluxos-fan", "apply", NULL
	};
	run_cmd(fan_argv, false, false);

	const char *const pmic_argv[] = {
		"/usr/sbin/fluxos-rk817-poweroff-prep", "--clear-only", NULL
	};
	run_cmd(pmic_argv, false, true);

	bool short_press = resolve_short_press_power("/data/short-press-power", "/run/fluxos.conf");
	const char *const pwron_argv[] = {
		"/usr/sbin/fluxos-rk817-poweroff-prep",
		short_press ? "--short-press" : "--long-press",
		NULL
	};
	run_cmd(pwron_argv, false, true);

	/* Setup 512 MiB LZ4 ZRAM after first frame so mkswap never competes with boot. */
	if (access("/sys/block/zram0/comp_algorithm", F_OK) == 0) {
		write_sysfs("/sys/block/zram0/comp_algorithm", "lz4\n");
		write_sysfs("/sys/block/zram0/disksize", "536870912\n");
		const char *const mkswap_argv[] = { "/sbin/mkswap", "/dev/zram0", NULL };
		if (run_cmd(mkswap_argv, false, true) == 0) {
			if (swapon("/dev/zram0",
				   SWAP_FLAG_PREFER | (100 << SWAP_FLAG_PRIO_SHIFT)) != 0) {
				const char *const swapon_argv[] = {
					"/sbin/swapon", "-p", "100", "/dev/zram0", NULL
				};
				run_cmd(swapon_argv, false, true);
			}
		}
	}

	/* Remount /data rw after first frame and persist storage-expanded size if needed. */
	mount(NULL, "/data", NULL, MS_REMOUNT | MS_NOATIME, NULL);
	if (access("/run/baseos-mark-storage-expanded", F_OK) == 0) {
		char sz[64];
		if (read_trimmed_file("/sys/block/mmcblk1/size", sz, sizeof(sz)) > 0) {
			ensure_dir("/data/fluxos", 0755);
			char line[72];
			snprintf(line, sizeof(line), "%s\n", sz);
			write_new_file("/data/fluxos/storage-expanded", line, 0644);
		}
		unlink("/run/baseos-mark-storage-expanded");
	}

	const char *const audio_watch[] = { "/usr/sbin/fluxos-rk817-audio", "watch", NULL };
	run_cmd(audio_watch, false, false);

	const char *const dev_argv[] = { "/etc/init.d/dev", NULL };
	run_cmd(dev_argv, false, false);

	/*
	 * Powered-on HOME+USB-C hot-plug polling (`baseos-usb-storage --watch`)
	 * is retired: users now enter USB Mass Storage from FluxUI's power menu
	 * (writes /data/usb-storage-next-boot and reboots). Powered-off
	 * HOME+USB-C (`baseos.usb_storage=1`) and next-boot flag handling in
	 * main() Step 7 remain active.
	 */

	const char *const wifi_argv[] = { "/usr/sbin/fluxos-wifi-load", NULL };
	run_cmd(wifi_argv, false, false);


	/* Probe eMMC bridge and check optional ROMs autostart hook in background. */
	pid_t ep = fork();
	if (ep == 0) {
		const char *const probe_argv[] = {
			"/usr/sbin/fluxos-emmc-bridge", "probe", NULL
		};
		if (run_cmd(probe_argv, false, true) == 0 &&
		    access("/data/fluxos/emmc-roms-hook.prompted", F_OK) != 0 &&
		    access("/data/baseos/emmc-roms-hook.prompted", F_OK) != 0 &&
		    access("/usr/sbin/fluxos-emmc-roms-hook", X_OK) == 0) {
			const char *const status_argv[] = {
				"/usr/sbin/fluxos-emmc-roms-hook", "status", NULL
			};
			char st_out[64];
			if (run_cmd_capture(status_argv, st_out, sizeof(st_out)) == 0 &&
			    strcmp(st_out, "not-installed") == 0) {
				write_new_file("/run/fluxos-emmc-roms-prompt-pending", "", 0644);
			}
		}
		_exit(0);
	}

	_exit(0);
}

static int run_self_test(void)
{
	unsigned char sb[2048];

	/* 1. exFAT superblock detection */
	memset(sb, 0, sizeof(sb));
	memcpy(sb + 3, "EXFAT   ", 8);
	const char *fs = detect_fs_type_buf(sb, sizeof(sb));
	if (!fs || strcmp(fs, "exfat") != 0) {
		fprintf(stderr, "FAIL: exfat detection got %s\n", fs ? fs : "NULL");
		return 1;
	}

	/* 2. ext4 superblock detection */
	memset(sb, 0, sizeof(sb));
	sb[1080] = 0x53;
	sb[1081] = 0xEF;
	fs = detect_fs_type_buf(sb, sizeof(sb));
	if (!fs || strcmp(fs, "ext4") != 0) {
		fprintf(stderr, "FAIL: ext4 detection got %s\n", fs ? fs : "NULL");
		return 1;
	}

	/* 3. FAT32 superblock detection */
	memset(sb, 0, sizeof(sb));
	sb[0] = 0xEB;
	sb[510] = 0x55;
	sb[511] = 0xAA;
	memcpy(sb + 82, "FAT32   ", 8);
	fs = detect_fs_type_buf(sb, sizeof(sb));
	if (!fs || strcmp(fs, "vfat") != 0) {
		fprintf(stderr, "FAIL: vfat detection got %s\n", fs ? fs : "NULL");
		return 1;
	}

	/* 4. Unknown superblock */
	memset(sb, 0, sizeof(sb));
	if (detect_fs_type_buf(sb, sizeof(sb)) != NULL) {
		fprintf(stderr, "FAIL: zeroed superblock should return NULL\n");
		return 1;
	}

	/* 5. Cmdline token & prefix matching */
	const char *c1 = "root=/dev/mmcblk1p2 baseos.usb_storage=1 quiet";
	const char *c2 = "root=/dev/mmcblk1p2 baseos.uboot_gpio=0 quiet";
	const char *c3 = "root=/dev/mmcblk1p2 quiet";
	if (!cmdline_has_token(c1, "baseos.usb_storage=1") ||
	    cmdline_has_token(c3, "baseos.usb_storage=1") ||
	    !cmdline_has_prefix(c2, "baseos.uboot_gpio=") ||
	    cmdline_has_prefix(c3, "baseos.uboot_gpio=")) {
		fprintf(stderr, "FAIL: cmdline parser mismatch\n");
		return 1;
	}

	/* 6. .aisupd scanner */
	char tmpl[] = "/tmp/baseos-init-test-XXXXXX";
	char *dir = mkdtemp(tmpl);
	if (!dir) {
		perror("mkdtemp");
		return 1;
	}
	if (has_aisupd_file(dir)) {
		fprintf(stderr, "FAIL: empty dir reported .aisupd\n");
		rmdir(dir);
		return 1;
	}
	char upd[256];
	snprintf(upd, sizeof(upd), "%s/update.aisupd", dir);
	write_new_file(upd, "test", 0644);
	bool found = has_aisupd_file(dir);
	unlink(upd);
	if (!found) {
		fprintf(stderr, "FAIL: did not detect update.aisupd\n");
		rmdir(dir);
		return 1;
	}

	/* 7. Inline fast baseos-config (--defer-shadow) parser & writer */
	char rel_path[256], cfg_path[256], shd_path[256], run_dir[256];
	snprintf(rel_path, sizeof(rel_path), "%s/release", dir);
	snprintf(cfg_path, sizeof(cfg_path), "%s/baseos.conf", dir);
	snprintf(shd_path, sizeof(shd_path), "%s/shadow.default", dir);
	snprintf(run_dir, sizeof(run_dir), "%s/run", dir);
	write_new_file(rel_path, "BASEOS_TARGET=Pocket-AIS\n", 0644);
	write_new_file(shd_path, "root:*:0:0:99999:7:::\n", 0600);
	write_new_file(cfg_path,
		       "# comment\n"
		       "hostname = my-ais # inline comment\n"
		       "mdns = false\n"
		       "headphone_pop_fix = true\n"
		       "short_press_power = true\n"
		       "frontend_id = fluxui--pocket-ais\n"
		       "selector_key = L1,R2,START\n",
		       0644);
	apply_baseos_config_fast_to(cfg_path, rel_path, shd_path, run_dir, false);

	char out_path[512], out_buf[512];
	snprintf(out_path, sizeof(out_path), "%s/shadow", run_dir);
	struct stat sh_st;
	if (stat(out_path, &sh_st) != 0 || (sh_st.st_mode & 0777) != 0600) {
		fprintf(stderr, "FAIL: shadow file missing or wrong mode\n");
		return 1;
	}
	unlink(out_path);
	snprintf(out_path, sizeof(out_path), "%s/fluxos.conf", run_dir);
	if (read_trimmed_file(out_path, out_buf, sizeof(out_buf)) <= 0 ||
	    strcmp(out_buf,
		   "hostname=my-ais\nmdns=false\nheadphone_pop_fix=true\nshort_press_power=true") != 0) {
		fprintf(stderr, "FAIL: fluxos.conf output mismatch:\n%s\n", out_buf);
		return 1;
	}

	/* 7b. short_press_power resolver (default true + conf false + flag override) */
	{
		char flag_path[512];
		snprintf(flag_path, sizeof(flag_path), "%s/short-press-power", dir);
		if (!resolve_short_press_power(flag_path, "/nonexistent")) {
			fprintf(stderr, "FAIL: resolve_short_press_power should default to true\n");
			return 1;
		}
		if (!resolve_short_press_power(flag_path, out_path)) {
			fprintf(stderr, "FAIL: resolve_short_press_power should honor fluxos.conf=true\n");
			return 1;
		}
		write_new_file(flag_path, "0\n", 0644);
		if (resolve_short_press_power(flag_path, out_path)) {
			fprintf(stderr, "FAIL: resolve_short_press_power flag=0 should override conf\n");
			return 1;
		}
		write_new_file(flag_path, "1\n", 0644);
		if (!resolve_short_press_power(flag_path, "/nonexistent")) {
			fprintf(stderr, "FAIL: resolve_short_press_power flag=1 should enable\n");
			return 1;
		}
		unlink(flag_path);
	}

	unlink(out_path);
	snprintf(out_path, sizeof(out_path), "%s/hostname", run_dir);
	unlink(out_path);
	snprintf(out_path, sizeof(out_path), "%s/hosts", run_dir);
	unlink(out_path);
	snprintf(out_path, sizeof(out_path), "%s/fluxos-config-target", run_dir);
	unlink(out_path);
	rmdir(run_dir);
	unlink(rel_path);
	unlink(cfg_path);
	unlink(shd_path);
	/* 8. Idempotent legacy directory migration */
	{
		char mig_old[256], mig_new[256], mig_file[300];
		snprintf(mig_old, sizeof(mig_old), "%s/baseos", dir);
		snprintf(mig_new, sizeof(mig_new), "%s/fluxos", dir);
		ensure_dir(mig_old, 0755);
		snprintf(mig_file, sizeof(mig_file), "%s/marker", mig_old);
		write_new_file(mig_file, "ok\n", 0644);
		migrate_legacy_dir(mig_old, mig_new, "fluxos", false);
		struct stat l_st;
		snprintf(mig_file, sizeof(mig_file), "%s/marker", mig_new);
		if (lstat(mig_old, &l_st) != 0 || !S_ISLNK(l_st.st_mode) ||
		    access(mig_file, R_OK) != 0) {
			fprintf(stderr, "FAIL: migrate_legacy_dir did not migrate cleanly\n");
			return 1;
		}
		/* Calling a second time must be a no-op */
		migrate_legacy_dir(mig_old, mig_new, "fluxos", false);
		unlink(mig_file);
		rmdir(mig_new);
		unlink(mig_old);
	}

	rmdir(dir);

	printf("baseos-init self-test OK\n");
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 2 && strcmp(argv[1], "--self-test") == 0)
		return run_self_test();

	/* Guard against accidental manual invocation on a live running system:
	 * BusyBox inittab spawns sysinit with ppid == 1 (or kernel spawns PID 1). */
	if (getpid() != 1 && getppid() != 1) {
		fprintf(stderr,
		        "baseos-init: refusing to run outside early init (pid=%d ppid=%d); "
		        "use --self-test for offline verification\n",
		        (int)getpid(), (int)getppid());
		return 1;
	}

	/* 1. Core virtual filesystems. */
	mount("proc", "/proc", "proc", MS_NODEV | MS_NOEXEC | MS_NOSUID, NULL);
	mount("sys", "/sys", "sysfs", MS_NODEV | MS_NOEXEC | MS_NOSUID, NULL);
	if (!devtmpfs_mounted())
		mount("dev", "/dev", "devtmpfs", 0, NULL);

	kmsg_log("fluxos: rk3562 fluxos-init start");
	write_sysfs("/sys/class/graphics/fbcon/cursor_blink", "0\n");
	/* Keep cold boot safely capped at stock 2.016 GHz when OC OPP table is active;
	 * FluxUI unlocks 2.208 GHz only when the user explicitly selects Overclock mode. */
	write_sysfs("/sys/devices/system/cpu/cpufreq/policy0/scaling_max_freq", "2016000\n");
	/* Pin DMC to top OPP during early boot to avoid LPDDR retraining stalls while loading
	 * squashfs/SDL/FluxUI; FluxUI relaxes DMC back to dmc_ondemand when the menu goes idle. */
	write_sysfs("/sys/class/devfreq/dmc/max_freq", "798000000\n");
	write_sysfs("/sys/class/devfreq/dmc/min_freq", "798000000\n");
	write_sysfs("/sys/class/devfreq/dmc/governor", "performance\n");
	/* Silence pwm-fan smart=1 window as early as /sys is mounted (zero shell glob). */
	for (int hi = 0; hi < 8; hi++) {
		char fan_path[96];
		snprintf(fan_path, sizeof(fan_path),
			 "/sys/devices/platform/pwm-fan/hwmon/hwmon%d/smart", hi);
		if (access(fan_path, W_OK) == 0) {
			write_sysfs(fan_path, "0\n");
			break;
		}
	}

	/* Ensure /dev/input mtime is non-zero for SDL2 without udev. */
	struct timespec input_ts[2] = {
		{ .tv_sec = 1, .tv_nsec = 0 },
		{ .tv_sec = 1, .tv_nsec = 0 }
	};
	utimensat(AT_FDCWD, "/dev/input", input_ts, 0);

	/* 2. Mount /usr/lib squashfs if present and not already mounted, then
	 * sequentially warm the boot-sorted front 24 MiB (LZ4-HC) in background. */
	const char *usr_lib_image = "/usr/share/fluxos/usr-lib.sqfs";
	struct stat img_st;
	if (stat(usr_lib_image, &img_st) == 0 && S_ISREG(img_st.st_mode) &&
	    !is_mountpoint("/usr/lib")) {
		if (mount_squashfs_loop(usr_lib_image, "/usr/lib")) {
			/* Warm both compressed squashfs backing blocks and decompressed VFS
			 * pages for libmali + libSDL2 in background before FluxUI dlopen(). */
			spawn_readahead(usr_lib_image, 24u * 1024u * 1024u);
			spawn_readahead("/usr/lib/libmali.so.1", 20u * 1024u * 1024u);
			spawn_readahead("/usr/lib/libSDL2-2.0.so.0", 4u * 1024u * 1024u);
		} else {
			kmsg_log("fluxos: failed to mount usr-lib.sqfs");
		}
	}

	/* 3. Pseudo & volatile filesystems. */
	ensure_dir("/dev/pts", 0755);
	ensure_dir("/dev/shm", 01777);
	mount("devpts", "/dev/pts", "devpts", 0, "gid=5,mode=620");
	mount("debugfs", "/sys/kernel/debug", "debugfs",
	      MS_NODEV | MS_NOEXEC | MS_NOSUID, NULL);
	mount("tmpfs", "/dev/shm", "tmpfs", 0, "mode=1777,size=512m");
	mount("tmpfs", "/tmp", "tmpfs", 0, "mode=1777,size=512m");
	mount("tmpfs", "/run", "tmpfs", 0, "mode=755,size=32m");
	mount("tmpfs", "/var", "tmpfs", 0, "mode=755,size=64m");

	ensure_dir("/var/lib", 0755);
	ensure_dir("/var/log", 0755);
	ensure_dir("/var/tmp", 01777);
	ensure_dir("/var/lib/alsa", 0755);
	ensure_dir("/var/empty", 0755);
	if (symlink("/run", "/var/run") != 0)
		(void)0;

	/* 4. Start minimal static input udev daemon asynchronously in parallel
	 * with /data + TF p4 mounts; wait for its parent to exit before returning
	 * so /run/udev/data/ is guaranteed ready before frontend-session starts. */
	const char *const udevd_argv[] = { "/usr/sbin/fluxos-udevd", "--daemon", NULL };
	pid_t udevd_pid = spawn_cmd_async(udevd_argv, false);

	/* 5. Persistent /data partition on TF card (PARTLABEL=userdata), ro before first frame. */
	ensure_dir("/data", 0755);
	char userdata_part[64];
	const char *userdata_dev = resolve_tf_part("userdata", "/dev/mmcblk1p3",
						   userdata_part, sizeof(userdata_part));
	if (mount(userdata_dev, "/data", "ext4", MS_RDONLY | MS_NOATIME, NULL) != 0)
		mount("tmpfs", "/data", "tmpfs", 0, NULL);

	/* 6. Start joystick RGB LED daemon in background. */
	const char *const ledd_argv[] = { "/usr/sbin/fluxos-ledd", "--daemon", NULL };
	run_cmd(ledd_argv, false, false);

	/* 7. Check for USB Mass Storage boot. */
	bool ums_enter = false;
	char cmdline[2048];
	if (read_trimmed_file("/proc/cmdline", cmdline, sizeof(cmdline)) < 0)
		cmdline[0] = '\0';

	if (access("/data/usb-storage-next-boot", F_OK) == 0) {
		ums_enter = true;
	} else if (cmdline_has_token(cmdline, "fluxos.usb_storage=1") ||
		   cmdline_has_token(cmdline, "baseos.usb_storage=1")) {
		ums_enter = true;
	} else if (!cmdline_has_prefix(cmdline, "fluxos.uboot_gpio=") &&
		   !cmdline_has_prefix(cmdline, "baseos.uboot_gpio=")) {
		const char *const should_argv[] = {
			"/usr/sbin/fluxos-usb-storage", "--should-enter", NULL
		};
		if (run_cmd(should_argv, false, true) == 0)
			ums_enter = true;
	}

	if (ums_enter) {
		char ums_part[64];
		char ums_line[80];
		const char *ums_dev = resolve_tf_part("FLUXOS", "/dev/mmcblk1p4",
						      ums_part, sizeof(ums_part));
		snprintf(ums_line, sizeof(ums_line), "%s\n", ums_dev);
		if (mount(NULL, "/data", NULL, MS_REMOUNT | MS_NOATIME, NULL) != 0)
			kmsg_log("fluxos-init: remount /data rw failed for UMS flag cleanup");
		unlink("/data/usb-storage-next-boot");
		write_new_file("/run/usb-storage-device", ums_line, 0644);
		const char *const ums_start[] = {
			"/usr/sbin/fluxos-usb-storage", "--start", ums_dev, NULL
		};
		run_cmd(ums_start, true, false);
	}

	/* 8. Normal boot path: early fb0 bootlogo, expand-storage, mount TF p4, A/B update, inline config. */
	const char *shadow_default = (access("/usr/share/fluxos/shadow", R_OK) == 0)
		? "/usr/share/fluxos/shadow"
		: "/etc/shadow";
	pid_t splash_pid = -1;
	if (!file_nonempty("/run/usb-storage-device")) {
		/* Draw early Linux fb0 bootlogo in parallel with TF p4 mount (preserves
		 * U-Boot fast cold boot and updates automatically via .aisupd rootfs OTA). */
		const char *logo_path = (access("/data/logo.bmp", R_OK) == 0)
			? "/data/logo.bmp"
			: "/usr/share/fluxos/logo.bmp";
		if (access(logo_path, R_OK) == 0 && access("/usr/bin/fbsplash", X_OK) == 0) {
			const char *const logo_argv[] = {
				"/usr/bin/fbsplash", "--bmp", logo_path, NULL
			};
			splash_pid = spawn_cmd_async(logo_argv, false);
		}
		migrate_legacy_dir("/data/baseos", "/data/fluxos", NULL, true);
		{
			struct stat legacy_st;
			if (lstat("/data/baseos", &legacy_st) == 0 && S_ISLNK(legacy_st.st_mode)) {
				(void)mount(NULL, "/data", NULL, MS_REMOUNT | MS_NOATIME, NULL);
				unlink("/data/baseos");
			}
		}

		bool need_expand = true;
		char exp_sz[64], cur_sz[64];
		if ((read_trimmed_file("/data/fluxos/storage-expanded", exp_sz, sizeof(exp_sz)) > 0 ||
		     read_trimmed_file("/data/baseos/storage-expanded", exp_sz, sizeof(exp_sz)) > 0) &&
		    read_trimmed_file("/sys/block/mmcblk1/size", cur_sz, sizeof(cur_sz)) > 0 &&
		    strcmp(exp_sz, cur_sz) == 0) {
			need_expand = false;
		}
		if (need_expand && access("/usr/sbin/expand-storage", X_OK) == 0) {
			const char *const exp_argv[] = { "/usr/sbin/expand-storage", NULL };
			if (run_cmd(exp_argv, true, true) == 0)
				write_new_file("/run/baseos-mark-storage-expanded", "", 0644);
			else
				kmsg_log("fluxos-init: expand-storage failed; will retry on next boot");
		}

		mount_tf_p4();
		if (is_mountpoint("/mnt/sdcard"))
			migrate_legacy_dir("/mnt/sdcard/.baseos", "/mnt/sdcard/.fluxos", NULL, false);

		if (access("/usr/sbin/fluxos-update", X_OK) == 0) {
			bool has_state = (access("/data/update/state", F_OK) == 0);
			bool has_upd = has_aisupd_file("/mnt/sdcard");
			if (has_state || has_upd) {
				mount(NULL, "/data", NULL, MS_REMOUNT | MS_NOATIME, NULL);
				if (has_state) {
					const char *const bc_argv[] = {
						"/usr/sbin/fluxos-update", "boot-check", NULL
					};
					run_cmd(bc_argv, true, true);
				}
				if (has_upd) {
					const char *const ap_argv[] = {
						"/usr/sbin/fluxos-update", "apply", NULL
					};
					run_cmd(ap_argv, true, true);
				}
				if (access("/run/fluxos-shutting-down", F_OK) == 0) {
					kmsg_log("fluxos-init: reboot in progress after fluxos-update; holding boot");
					for (;;)
						sleep(30);
				}
			}
		}


		const char *cfg_src = "/dev/null";
		if (is_mountpoint("/mnt/sdcard")) {
			cfg_src = (access("/mnt/sdcard/fluxos.conf", R_OK) == 0)
				? "/mnt/sdcard/fluxos.conf"
				: "/mnt/sdcard/baseos.conf";
		}
		apply_baseos_config_fast_to(cfg_src, "/etc/fluxos-release",
					    shadow_default, "/run", true);
	} else {
		apply_baseos_config_fast_to("/dev/null", "/etc/fluxos-release",
					    shadow_default, "/run", true);
	}

	/* Ensure baseos-udevd initial /run/udev/data/ scan completed before frontend-session. */
	if (udevd_pid > 0) {
		int status = 0;
		while (waitpid(udevd_pid, &status, 0) < 0 && errno == EINTR)
			;
	}

	/* Ensure early fb0 bootlogo finished and closed /dev/fb0 before frontend-session. */
	if (splash_pid > 0) {
		int status = 0;
		while (waitpid(splash_pid, &status, 0) < 0 && errno == EINTR)
			;
	}

	/* 9. Background hardware prep & deferred post-first-frame services. */
	spawn_hw_prep();
	spawn_deferred_services();

	kmsg_log("fluxos: rk3562 fluxos-init done");
	return 0;
}
