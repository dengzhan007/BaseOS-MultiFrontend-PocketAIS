/* gptslot — A/B rootfs (+ optional A/B boot_fit) slot arithmetic for the BaseOS GPT.
 *
 * Supports two fail-closed RK3562 Pocket AIS GPT layouts:
 *
 * 1. Legacy 4-partition layout:
 *      p1  boot      128 MiB FAT32 (LBA 32768..294911)
 *      p2  rootfs    256 MiB ext4 ro, sliding A/B inside LBA 294912..1343487
 *      p3  userdata  256 MiB ext4 (/data, LBA 1343488..1867775)
 *      p4  BASEOS-AIS
 *      p5  (empty)
 *
 * 2. 5-entry A/B boot_fit layout (reuses the exact same 128 MiB boot window):
 *      p1  boot      64 MiB static read-only FAT32 (LBA 32768..163839)
 *      p5  boot_fit  32 MiB raw FIT, sliding A/B inside LBA 163840..294911
 *      p2  rootfs    256 MiB ext4 ro, sliding A/B inside LBA 294912..1343487
 *      p3  userdata  256 MiB ext4 (/data, LBA 1343488..1867775)
 *      p4  BASEOS-AIS
 *
 * Usage:
 *   gptslot <device> geometry         print eval-able SLOT_* (and BOOT_FIT_*) variables
 *   gptslot <device> flip             atomically flip rootfs (and boot_fit if present)
 *   gptslot <device> migrate-bootfit  convert legacy 128 MiB p1 to 64 MiB p1 + 32 MiB A/B p5
 *
 * Exit: 0 success, 2 usage/IO/invalid-layout. Refuses /dev/mmcblk0*.
 */
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "gpt.h"

#define IDX_BOOT 0      /* p1: BASEOS_BOOT */
#define IDX_ROOTFS 1    /* p2: active A/B rootfs */
#define IDX_AFTER 2     /* p3: userdata (/data), first partition after A/B rootfs region */
#define IDX_BOOT_FIT 4  /* p5: optional active A/B raw boot_fit */

#define HIDDEN_ATTR 0xC000000000000000ULL

/* LINUX_FS_GUID (0fc63daf-8483-4772-8e79-3d69d8477de4) in mixed-endian GPT layout */
static const uint8_t LINUX_FS_TYPE_GUID[16] = {
	0xaf, 0x3d, 0xc6, 0x0f, 0x83, 0x84, 0x72, 0x47,
	0x8e, 0x79, 0x3d, 0x69, 0xd8, 0x47, 0x7d, 0xe4,
};

/* Deterministic boot_fit unique GUID (9f356200-a150-4b05-8a05-000000000005) */
static const uint8_t BOOT_FIT_UNIQ_GUID[16] = {
	0x00, 0x62, 0x35, 0x9f, 0x50, 0xa1, 0x05, 0x4b,
	0x8a, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x05,
};

struct slots {
	uint64_t base;              /* first LBA of the two-slot rootfs region */
	uint64_t sectors;           /* sectors per rootfs slot */
	uint64_t active;            /* start LBA of the active rootfs slot */
	uint64_t inactive;          /* start LBA of the inactive rootfs slot */
	char letter;                /* 'A' or 'B' */
	int has_boot_fit;           /* 1 if p5 boot_fit is present */
	uint64_t boot_fit_base;     /* first LBA of the two-slot boot_fit region */
	uint64_t boot_fit_sectors;  /* sectors per boot_fit slot */
	uint64_t boot_fit_active;   /* start LBA of active boot_fit slot */
	uint64_t boot_fit_inactive; /* start LBA of inactive boot_fit slot */
};

static int fail(const char *msg) {
	fprintf(stderr, "gptslot: %s\n", msg);
	return 2;
}

static void gpt_set_name(uint8_t *e, const char *ascii) {
	memset(e + GPT_E_NAME, 0, ENTRY_SIZE - GPT_E_NAME);
	for (size_t i = 0; ascii[i] && (i * 2 + 1) < (ENTRY_SIZE - GPT_E_NAME); i++) {
		e[GPT_E_NAME + i * 2] = (uint8_t)ascii[i];
		e[GPT_E_NAME + i * 2 + 1] = 0;
	}
}

/* Read the primary header and entry table. Returns 0 on success. */
static int read_gpt(int fd, uint8_t *hdr, uint8_t *table) {
	if (pread(fd, hdr, SECTOR, 1 * SECTOR) != SECTOR) return -1;
	if (memcmp(hdr, "EFI PART", 8) != 0) return -1;
	if (gpt_rd32(hdr + 80) != NUM_ENTRIES || gpt_rd32(hdr + 84) != ENTRY_SIZE) return -1;
	uint64_t entries_lba = gpt_rd64(hdr + 72);
	if (entries_lba < 2 || entries_lba > (uint64_t)INT64_MAX / SECTOR) return -1;
	if (pread(fd, table, TABLE_BYTES, (off_t)(entries_lba * SECTOR)) != TABLE_BYTES) return -1;
	return 0;
}

/* Derive and validate the A/B geometry (legacy 4-entry or 5-entry boot_fit). Returns 0 on success. */
static int derive(const uint8_t *table, struct slots *s) {
	memset(s, 0, sizeof(*s));
	const uint8_t *boot = table + IDX_BOOT * ENTRY_SIZE;
	const uint8_t *root = table + IDX_ROOTFS * ENTRY_SIZE;
	const uint8_t *after = table + IDX_AFTER * ENTRY_SIZE;
	const uint8_t *bfit = table + IDX_BOOT_FIT * ENTRY_SIZE;

	if (gpt_entry_empty(boot) || gpt_entry_empty(root) || gpt_entry_empty(after))
		return -1;
	if (!gpt_name_is(boot, "boot") || !gpt_name_is(root, "rootfs")) return -1;

	uint64_t boot_end = gpt_rd64(boot + GPT_E_END);
	uint64_t root_start = gpt_rd64(root + GPT_E_START);
	uint64_t root_end = gpt_rd64(root + GPT_E_END);
	if (root_end <= root_start) return -1;

	if (!gpt_entry_empty(bfit)) {
		if (!gpt_name_is(bfit, "boot_fit")) return -1;
		uint64_t bf_start = gpt_rd64(bfit + GPT_E_START);
		uint64_t bf_end = gpt_rd64(bfit + GPT_E_END);
		if (bf_end <= bf_start) return -1;
		s->has_boot_fit = 1;
		s->boot_fit_base = boot_end + 1;
		s->boot_fit_sectors = bf_end - bf_start + 1;
		if (s->boot_fit_base > UINT64_MAX - s->boot_fit_sectors ||
		    s->boot_fit_sectors > (UINT64_MAX - s->boot_fit_base) / 2)
			return -1;
		s->base = s->boot_fit_base + 2 * s->boot_fit_sectors;
		if (bf_start == s->boot_fit_base) {
			s->boot_fit_active = s->boot_fit_base;
			s->boot_fit_inactive = s->boot_fit_base + s->boot_fit_sectors;
		} else if (bf_start == s->boot_fit_base + s->boot_fit_sectors) {
			s->boot_fit_active = s->boot_fit_base + s->boot_fit_sectors;
			s->boot_fit_inactive = s->boot_fit_base;
		} else {
			return -1;
		}
	} else {
		s->base = boot_end + 1;
	}

	s->sectors = root_end - root_start + 1;

	if (root_start == s->base) {
		s->letter = 'A';
		s->active = s->base;
		s->inactive = s->base + s->sectors;
	} else if (root_start == s->base + s->sectors) {
		s->letter = 'B';
		s->active = s->base + s->sectors;
		s->inactive = s->base;
	} else {
		return -1;
	}

	/* When boot_fit is present, its active slot letter must match rootfs. */
	if (s->has_boot_fit) {
		char bf_letter = (s->boot_fit_active == s->boot_fit_base) ? 'A' : 'B';
		if (bf_letter != s->letter) return -1;
	}

	if (s->base > UINT64_MAX - s->sectors || s->sectors > (UINT64_MAX - s->base) / 2)
		return -1;
	if (gpt_rd64(after + GPT_E_START) != s->base + 2 * s->sectors) return -1;
	return 0;
}

static int commit(int fd, uint8_t *hdr, uint8_t *table) {
	uint32_t table_crc = gpt_crc32(table, TABLE_BYTES);
	uint64_t backup_hdr_lba = gpt_rd64(hdr + 32);
	if (backup_hdr_lba < 3 || backup_hdr_lba > (uint64_t)INT64_MAX / SECTOR)
		return fail("invalid backup GPT header LBA");
	uint64_t backup_entries_lba = backup_hdr_lba - 2;
	uint64_t primary_entries_lba = gpt_rd64(hdr + 72);
	if (primary_entries_lba < 2 || primary_entries_lba > (uint64_t)INT64_MAX / SECTOR)
		return fail("invalid primary GPT entry table LBA");

	uint8_t backup[SECTOR];
	if (pread(fd, backup, SECTOR, (off_t)(backup_hdr_lba * SECTOR)) != SECTOR ||
	    memcmp(backup, "EFI PART", 8) != 0)
		return fail("no backup GPT header");
	if (gpt_rd64(backup + 72) != backup_entries_lba)
		return fail("backup GPT entry table is not where the header says");

	gpt_wr32(hdr + 88, table_crc);
	gpt_wr32(hdr + 16, 0);
	gpt_wr32(hdr + 16, gpt_crc32(hdr, 92));
	gpt_wr32(backup + 88, table_crc);
	gpt_wr32(backup + 16, 0);
	gpt_wr32(backup + 16, gpt_crc32(backup, 92));

	if (pwrite(fd, table, TABLE_BYTES, (off_t)(backup_entries_lba * SECTOR)) != TABLE_BYTES)
		return fail("write backup entries");
	if (pwrite(fd, backup, SECTOR, (off_t)(backup_hdr_lba * SECTOR)) != SECTOR)
		return fail("write backup header");
	if (fsync(fd) != 0) return fail("fsync backup");

	if (pwrite(fd, table, TABLE_BYTES, (off_t)(primary_entries_lba * SECTOR)) != TABLE_BYTES)
		return fail("write primary entries");
	if (pwrite(fd, hdr, SECTOR, 1 * SECTOR) != SECTOR)
		return fail("write primary header");
	if (fsync(fd) != 0) return fail("fsync primary");
	return 0;
}

static int path_is_internal_emmc(const char *p) {
	if (!p || strncmp(p, "/dev/mmcblk0", 12) != 0) return 0;
	char next = p[12];
	return next == '\0' || next < '0' || next > '9';
}

static int is_internal_emmc(const char *path) {
	if (path_is_internal_emmc(path)) return 1;
	char resolved[PATH_MAX];
	if (realpath(path, resolved) && path_is_internal_emmc(resolved)) return 1;
	return 0;
}

int main(int argc, char **argv) {
	if (argc != 3) {
		fprintf(stderr, "usage: gptslot <device> geometry|flip|migrate-bootfit\n");
		return 2;
	}
	const char *dev = argv[1], *cmd = argv[2];
	int mode = 0; /* 0 = geometry, 1 = flip, 2 = migrate-bootfit */
	if (strcmp(cmd, "flip") == 0) mode = 1;
	else if (strcmp(cmd, "migrate-bootfit") == 0) mode = 2;
	else if (strcmp(cmd, "geometry") != 0) {
		fprintf(stderr, "usage: gptslot <device> geometry|flip|migrate-bootfit\n");
		return 2;
	}

	gpt_crc32_init();

	if (is_internal_emmc(dev))
		return fail("REFUSING to modify internal eMMC /dev/mmcblk0");
	int fd = open(dev, mode ? O_RDWR : O_RDONLY);
	if (fd < 0) return fail("cannot open device");

	uint8_t hdr[SECTOR], table[TABLE_BYTES];
	if (read_gpt(fd, hdr, table) != 0) {
		close(fd);
		return fail("no usable primary GPT");
	}

	struct slots s;
	if (derive(table, &s) != 0) {
		close(fd);
		return fail("not a BaseOS A/B layout");
	}

	if (mode == 0) {
		printf("SLOT_ACTIVE=%c\n", s.letter);
		printf("SLOT_BASE=%llu\n", (unsigned long long)s.base);
		printf("SLOT_SECTORS=%llu\n", (unsigned long long)s.sectors);
		printf("SLOT_ACTIVE_START=%llu\n", (unsigned long long)s.active);
		printf("SLOT_INACTIVE_START=%llu\n", (unsigned long long)s.inactive);
		if (s.has_boot_fit) {
			printf("BOOT_FIT_BASE=%llu\n", (unsigned long long)s.boot_fit_base);
			printf("BOOT_FIT_SECTORS=%llu\n", (unsigned long long)s.boot_fit_sectors);
			printf("BOOT_FIT_ACTIVE_START=%llu\n", (unsigned long long)s.boot_fit_active);
			printf("BOOT_FIT_INACTIVE_START=%llu\n", (unsigned long long)s.boot_fit_inactive);
		}
		close(fd);
		return 0;
	}

	if (mode == 2) {
		if (s.has_boot_fit) {
			close(fd);
			printf("boot_fit already present (slot %c, start %llu)\n",
			       s.letter, (unsigned long long)s.boot_fit_active);
			return 0;
		}
		uint8_t *boot = table + IDX_BOOT * ENTRY_SIZE;
		uint8_t *bfit = table + IDX_BOOT_FIT * ENTRY_SIZE;
		uint64_t boot_start = gpt_rd64(boot + GPT_E_START);
		uint64_t boot_end = gpt_rd64(boot + GPT_E_END);
		uint64_t boot_sectors = boot_end - boot_start + 1;
		/* Legacy p1 must be exactly 128 MiB (262144 sectors): split into 64 MiB boot + 2 x 32 MiB boot_fit. */
		if (boot_sectors != 128ULL * 2048ULL) {
			close(fd);
			return fail("migrate-bootfit requires legacy 128 MiB boot partition");
		}
		uint64_t new_boot_sectors = 64ULL * 2048ULL;
		uint64_t bf_sectors = 32ULL * 2048ULL;
		uint64_t bf_base = boot_start + new_boot_sectors;
		uint64_t bf_active = (s.letter == 'A') ? bf_base : (bf_base + bf_sectors);

		gpt_wr64(boot + GPT_E_END, boot_start + new_boot_sectors - 1);

		memset(bfit, 0, ENTRY_SIZE);
		memcpy(bfit + GPT_E_TYPE, LINUX_FS_TYPE_GUID, 16);
		memcpy(bfit + 16, BOOT_FIT_UNIQ_GUID, 16);
		gpt_wr64(bfit + GPT_E_START, bf_active);
		gpt_wr64(bfit + GPT_E_END, bf_active + bf_sectors - 1);
		gpt_wr64(bfit + GPT_E_ATTR, HIDDEN_ATTR);
		gpt_set_name(bfit, "boot_fit");

		int rc = commit(fd, hdr, table);
		close(fd);
		if (rc != 0) return rc;
		printf("migrated p1->64MiB + p5 boot_fit (slot %c, start %llu)\n",
		       s.letter, (unsigned long long)bf_active);
		return 0;
	}

	uint8_t *root = table + IDX_ROOTFS * ENTRY_SIZE;
	gpt_wr64(root + GPT_E_START, s.inactive);
	gpt_wr64(root + GPT_E_END, s.inactive + s.sectors - 1);
	if (s.has_boot_fit) {
		uint8_t *bfit = table + IDX_BOOT_FIT * ENTRY_SIZE;
		gpt_wr64(bfit + GPT_E_START, s.boot_fit_inactive);
		gpt_wr64(bfit + GPT_E_END, s.boot_fit_inactive + s.boot_fit_sectors - 1);
	}

	int rc = commit(fd, hdr, table);
	close(fd);
	if (rc != 0) return rc;

	if (s.has_boot_fit) {
		printf("rootfs+boot_fit slot %c -> %c (rootfs %llu, boot_fit %llu)\n",
		       s.letter, s.letter == 'A' ? 'B' : 'A',
		       (unsigned long long)s.inactive,
		       (unsigned long long)s.boot_fit_inactive);
	} else {
		printf("rootfs slot %c -> %c (start %llu)\n", s.letter, s.letter == 'A' ? 'B' : 'A',
		       (unsigned long long)s.inactive);
	}
	return 0;
}
