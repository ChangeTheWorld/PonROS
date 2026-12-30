// SPDX-License-Identifier: GPL-2.0-only
/*
 * RouterOS ARM64 RAMBoot Stage-1 Pre-Init
 *
 * Hydrates /dev/ram0 (Linux brd on-demand RAM block device) sparsely from
 * /ros_disk.img, triggers kernel GPT partition scan (ram0p1 / ram0p2),
 * unlinks /ros_disk.img from rootfs tmpfs to avoid double memory usage,
 * and execs MikroTik's stage-2 /init.ros as PID 1.
 *
 * Author: Enceka <enceka@yeah.net>
 */

#define _GNU_SOURCE
#include <dirent.h>
#include <endian.h>
#include <errno.h>
#include "persist.h"
#include <fcntl.h>
#include <linux/fs.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#define CHUNK_SIZE 4096
#define DISK_IMAGE "/ros_disk.img"
#define RAM_DEV    "/dev/ram0"
#define NEXT_INIT  "/init.ros"

static int is_zero_page(const uint64_t *buf, size_t nwords)
{
	for (size_t i = 0; i < nwords; i++) {
		if (buf[i] != 0)
			return 0;
	}
	return 1;
}

static void kmsg(const char *msg)
{
	int fd = open("/dev/kmsg", O_WRONLY);

	if (fd < 0)
		fd = open("/dev/console", O_WRONLY);
	if (fd >= 0) {
		ssize_t unused = write(fd, msg, strlen(msg));
		(void)unused;
		close(fd);
	}
}

#define PERSIST "/mnt/persist"
#define STATE PERSIST "/ponros"
#define RAM "/mnt/ram"
#define STAGING RAM "/.ponros-tmp"
#define PARTITION "/dev/ram0p2"

static uint32_t gpt_crc(const uint8_t *data, size_t len)
{
	uint32_t crc = ~0U;
	while (len--) {
		crc ^= *data++;
		for (int i = 0; i < 8; i++)
			crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320U : 0);
	}
	return ~crc;
}

/* Both GPT headers are little-endian on this ARM64 target. */
static int disk_identity(int disk)
{
	uint8_t headers[2][512], id[20];
	uint64_t bytes;
	uint32_t sizes[2];
	if (ioctl(disk, BLKGETSIZE64, &bytes) || bytes < 1536)
		return -1;
	off_t offsets[2] = {512};
	for (int i = 0; i < 2; i++) {
		uint8_t *h = headers[i];
		uint32_t crc;
		if (pread(disk, h, 512, offsets[i]) != 512 || memcmp(h, "EFI PART", 8))
			return -1;
		memcpy(&sizes[i], h + 12, 4);
		memcpy(&crc, h + 16, 4);
		memset(h + 16, 0, 4);
		if (sizes[i] < 92 || sizes[i] > 512 || crc != gpt_crc(h, sizes[i]))
			return -1;
		if (i == 0) {
			/* The image may end before the RAM disk does. */
			uint64_t alt_lba;

			memcpy(&alt_lba, h + 32, sizeof(alt_lba));
			alt_lba = le64toh(alt_lba);
			if (alt_lba < 2 || alt_lba >= bytes / 512 || alt_lba > INT64_MAX / 512)
				return -1;
			offsets[1] = alt_lba * 512;
		}
	}
	int fd = open(STATE "/disk_id.bin", O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0) {
		if (errno != ENOENT || pread(disk, id, 4, 440) != 4)
			return -1;
		memcpy(id + 4, headers[0] + 56, 16);
		return atomic_write(STATE "/disk_id.bin", id, sizeof(id), 0600);
	}
	struct stat st;
	bool valid = !fstat(fd, &st) && S_ISREG(st.st_mode) &&
		st.st_size == 20 && read(fd, id, sizeof(id)) == 20;
	close(fd);
	if (!valid)
		return -1;
	for (int i = 1; i >= 0; i--) {
		uint8_t *h = headers[i];
		memcpy(h + 56, id + 4, 16);
		uint32_t crc = gpt_crc(h, sizes[i]);
		memcpy(h + 16, &crc, 4);
		if (pwrite(disk, h, 512, offsets[i]) != 512)
			return -1;
	}
	return pwrite(disk, id, 4, 440) == 4 ? 0 : -1;
}

static void restore_clock(void)
{
	char buf[12];
	int fd = open(STATE "/clock.epoch", O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0)
		return;
	ssize_t n = read(fd, buf, sizeof(buf));
	close(fd);
	/* Valid epochs are ten decimal digits, optionally followed by a newline. */
	if (n != 10 && (n != 11 || buf[10] != '\n'))
		return;
	long long epoch = 0;
	for (int i = 0; i < 10; i++) {
		if (buf[i] < '0' || buf[i] > '9')
			return;
		epoch = epoch * 10 + buf[i] - '0';
	}
	struct timespec ts;
	if (epoch < MIN_VALID_EPOCH || epoch >= 4102444800LL ||
	    clock_gettime(CLOCK_REALTIME, &ts) || ts.tv_sec >= epoch)
		return;
	ts = (struct timespec){ .tv_sec = epoch };
	if (!clock_settime(CLOCK_REALTIME, &ts))
		kmsg("ros-preinit: restored clock from rootfs_data\n");
}

static void restore_mbr(int disk)
{
	uint8_t mbr[MBR_LICENSE_BYTES];
	struct stat st;
	int fd = open(STATE "/disk_mbr.bin", O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0)
		return;
	bool valid = !fstat(fd, &st) && S_ISREG(st.st_mode) &&
		st.st_size == MBR_LICENSE_BYTES &&
		read(fd, mbr, sizeof(mbr)) == MBR_LICENSE_BYTES;
	close(fd);
	if (!valid)
		return;
	bool has_license = false;
	for (size_t i = 0; i < MBR_LICENSE_KEY_END; i++)
		if (mbr[i]) {
			has_license = true;
			break;
		}
	if (has_license && pwrite(disk, mbr, sizeof(mbr), 0) == sizeof(mbr))
		kmsg("ros-preinit: restored license sector from rootfs_data\n");
}

static bool prepare_state(int disk)
{
	for (int i = 0; !volume_present(); i++) {
		if (i == 30) {
			kmsg("ros-preinit: rootfs_data unavailable, using RAMBoot\n");
			return false;
		}
		usleep(100000);
	}
	if (ensure_dir("/mnt") || ensure_dir(PERSIST) || ensure_dir(RAM) ||
	    mount(VOLUME, PERSIST, "ubifs", MS_NOATIME, NULL)) {
		kmsg("ros-preinit: UBIFS mount failed, using RAMBoot\n");
		return false;
	}
	restore_clock();
	if (ensure_dir(STATE) || ensure_dir(STATE "/rw") || disk_identity(disk)) {
		kmsg("ros-preinit: persistent directory or disk identity failed, using RAMBoot\n");
		umount(PERSIST);
		return false;
	}
	restore_mbr(disk);
	return true;
}

static int has_store(void)
{
	int fd = open(STATE "/rw/store", DIR_FLAGS);
	if (fd < 0)
		return errno == ENOENT ? 0 : -1;
	DIR *dir = fdopendir(fd);
	if (!dir) {
		close(fd);
		return -1;
	}
	struct dirent *entry;
	errno = 0;
	while ((entry = readdir(dir)))
		if (strcmp(entry->d_name, ".") && strcmp(entry->d_name, "..") &&
		    strncmp(entry->d_name, ".ponros-tmp", 11))
			break;
	int result = entry ? 1 : (errno ? -1 : 0);
	closedir(dir);
	return result;
}

static int hydrate(void)
{
	static const char stub[] = "#!/bin/sh\nexec /flash/ponros/rc.local\n";
	char buf[128];
	int existing = has_store();
	if (existing < 0)
		return -1;
	const char *rw = existing ? STAGING : RAM "/rw";
	int files = 0;
	if (existing) {
		if (mkdir(STAGING, 0755))
			return -1;
		files = copy_tree(STATE "/rw", STAGING, NULL);
		if (files < 0)
			return -1;
		/* The staged tree excludes autorun.scr and the old firmware hook. */
	}
	snprintf(buf, sizeof(buf), "%s/disk", rw);
	if (ensure_dir(buf))
		return -1;
	snprintf(buf, sizeof(buf), "%s/disk/rc.local", rw);
	if (atomic_write(buf, stub, sizeof(stub) - 1, 0755))
		return -1;
	if (existing && renameat2(AT_FDCWD, STAGING, AT_FDCWD, RAM "/rw", RENAME_EXCHANGE))
		return -1;
	if (existing && unlink(STATE "/rw/REBOOT") && errno != ENOENT)
		return -1;
	/* Only allow writeback after successful hydration. */
	if (atomic_write(RAM "/ponros/persist-ready", "", 0, 0600))
		return -1;
	if (existing) {
		snprintf(buf, sizeof(buf), "ros-preinit: persistent mode active (hydrated %d files from " VOLUME ")\n", files);
		kmsg(buf);
	} else {
		kmsg("ros-preinit: first persistent boot (defconf active)\n");
	}
	return 0;
}

static void restore_state(void)
{
	for (int i = 0; i < 30 && access(PARTITION, F_OK); i++)
		usleep(50000);
	if (mount(PARTITION, RAM, "ext4", 0, NULL)) {
		kmsg("ros-preinit: ram0p2 mount failed, using RAMBoot\n");
	} else {
		if (hydrate())
			kmsg("ros-preinit: hydration failed, writeback disabled\n");
		sync();
		if (umount(RAM))
			kmsg("ros-preinit: ram0p2 unmount failed\n");
	}
	sync();
	if (umount(PERSIST))
		kmsg("ros-preinit: UBIFS unmount failed\n");
}

int main(int argc, char **argv, char **envp)
{
	uint64_t buf[CHUNK_SIZE / sizeof(uint64_t)];
	int img_fd, ram_fd, flash;
	off_t offset = 0;
	size_t written_pages = 0;
	char logbuf[160];

	(void)argc;
	mkdir("/dev", 0755);
	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);

	img_fd = open(DISK_IMAGE, O_RDONLY);
	if (img_fd < 0) {
		snprintf(logbuf, sizeof(logbuf),
			 "ros-preinit: missing %s (errno=%d)\n",
			 DISK_IMAGE, errno);
		kmsg(logbuf);
		return 1;
	}

	ram_fd = open(RAM_DEV, O_RDWR);
	if (ram_fd < 0) {
		snprintf(logbuf, sizeof(logbuf),
			 "ros-preinit: open %s failed (errno=%d)\n",
			 RAM_DEV, errno);
		kmsg(logbuf);
		close(img_fd);
		return 1;
	}

	for (;;) {
		ssize_t n = read(img_fd, buf, CHUNK_SIZE);

		if (!n)
			break;
		if (n != CHUNK_SIZE) {
			kmsg("ros-preinit: incomplete disk image read\n");
			return 1;
		}

		if (!is_zero_page(buf, CHUNK_SIZE / sizeof(uint64_t))) {
			if (pwrite(ram_fd, buf, CHUNK_SIZE, offset) != CHUNK_SIZE) {
				snprintf(logbuf, sizeof(logbuf),
					 "ros-preinit: pwrite failed at %lld (errno=%d)\n",
					 (long long)offset, errno);
				kmsg(logbuf);
				return 1;
			}
			written_pages++;
		}
		offset += n;
	}

	mkdir("/proc", 0555);
	mkdir("/sys", 0555);
	bool proc = !mount("proc", "/proc", "proc", 0, NULL);
	bool sys = !mount("sysfs", "/sys", "sysfs", 0, NULL);
	bool active = proc && sys && persistent() && prepare_state(ram_fd);

	if (fsync(ram_fd) || ioctl(ram_fd, BLKRRPART, 0) < 0) {
		snprintf(logbuf, sizeof(logbuf),
			 "ros-preinit: disk sync or partition scan failed (errno=%d)\n", errno);
		kmsg(logbuf);
		return 1;
	}
	close(ram_fd);
	close(img_fd);
	if (active)
		restore_state();
	if (sys) {
		int fw = open("/sys/module/firmware_class/parameters/path", O_WRONLY);
		if (fw >= 0) {
			static const char fw_path[] = "/flash/ponros/wifi/firmware";
			ssize_t unused = write(fw, fw_path, sizeof(fw_path) - 1);
			(void)unused;
			close(fw);
		}
		umount("/sys");
	}
	if (proc)
		umount("/proc");
	/* The RouterOS disk scanner appends the partition number directly. */
	if (symlink("ram0p1", "/dev/ram01") || symlink("ram0p2", "/dev/ram02"))
		kmsg("ros-preinit: could not create partition aliases\n");

	/* The virtual disk has no RouterBOARD MTD controller. */
	flash = open("/flash-uefi.ko", O_RDONLY);
	if (flash >= 0) {
		if (syscall(SYS_finit_module, flash, "", 0))
			kmsg("ros-preinit: flash-uefi load failed\n");
		close(flash);
		unlink("/flash-uefi.ko");
	}
	/* Free the initramfs copy immediately so RAM holds only one sparse copy. */
	unlink(DISK_IMAGE);

	snprintf(logbuf, sizeof(logbuf),
		 "ros-preinit: hydrated %s (%zu KiB non-zero of %lld KiB), chaining %s\n",
		 RAM_DEV, written_pages * 4, (long long)(offset / 1024), NEXT_INIT);
	kmsg(logbuf);

	/* Stage two re-execs /init when starting its helper processes. */
	if (rename(NEXT_INIT, "/init") < 0) {
		kmsg("ros-preinit: cannot restore /init\n");
		return 1;
	}
	umount2("/dev", MNT_DETACH);
	argv[0] = (char *)"/init";
	execve(argv[0], argv, envp);

	snprintf(logbuf, sizeof(logbuf),
		 "ros-preinit: execve /init failed (errno=%d)\n", errno);
	kmsg(logbuf);
	return 1;
}
