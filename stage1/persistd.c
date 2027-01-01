// SPDX-License-Identifier: GPL-2.0-only
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <mntent.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/inotify.h>
#include <sys/mount.h>
#include <sys/signalfd.h>
#include <time.h>
#include <unistd.h>
#include "persist.h"

#define MOUNT "/ram/persist"
#define SOURCE "/flash/rw"
#define PIDFILE "/ram/ponros-persist-d.pid"
#define CLOCK_FILE MOUNT "/ponros/clock.epoch"
#define MBR_FILE MOUNT "/ponros/disk_mbr.bin"
#define RAM_DISK "/dev/ram0"
#define EVENTS (IN_MODIFY | IN_CLOSE_WRITE | IN_MOVED_TO | IN_MOVED_FROM | IN_DELETE | IN_CREATE | IN_ATTRIB)

static int notify_fd, disk_watch, root_watch;

static int mount_state(void)
{
	if (ensure_dir(MOUNT))
		return -1;
	FILE *fp = setmntent("/proc/mounts", "r");
	if (!fp)
		return -1;
	struct mntent *entry;
	bool mounted = false;
	while ((entry = getmntent(fp))) {
		if (strcmp(entry->mnt_dir, MOUNT))
			continue;
		mounted = !strcmp(entry->mnt_type, "ubifs") && !strcmp(entry->mnt_fsname, VOLUME);
		endmntent(fp);
		return mounted ? 0 : -1;
	}
	endmntent(fp);
	return mount(VOLUME, MOUNT, "ubifs", MS_NOATIME, NULL);
}

static int watch_dir(int fd, bool root, bool disk)
{
	char path[64];
	snprintf(path, sizeof(path), "/proc/self/fd/%d", fd);
	int wd = inotify_add_watch(notify_fd, path, EVENTS | IN_ONLYDIR);
	if (wd < 0)
		return -1;
	if (disk)
		disk_watch = wd;
	if (root)
		root_watch = wd;
	return 0;
}

static int changed(void)
{
	char buf[16384] __attribute__((aligned(__alignof__(struct inotify_event))));
	ssize_t len = read(notify_fd, buf, sizeof(buf));
	if (len <= 0)
		return -1;
	int state = 0;
	for (char *p = buf; p < buf + len; ) {
		struct inotify_event *event = (void *)p;
		p += sizeof(*event) + event->len;
		if (event->mask & (IN_Q_OVERFLOW | IN_IGNORED)) {
			state = 1;
			continue;
		}
		if (event->len && excluded(event->name, event->wd == disk_watch))
			continue;
		if (event->wd == root_watch && (event->mask & IN_ISDIR) && event->len &&
		    strcmp(event->name, "store") && strcmp(event->name, "disk") &&
		    strcmp(event->name, "cm") && strcmp(event->name, "pckg"))
			continue;
		if (event->wd == root_watch && event->len && !strcmp(event->name, "REBOOT") &&
		    (event->mask & (IN_CREATE | IN_CLOSE_WRITE | IN_MOVED_TO)))
			return 2;
		state = 1;
	}
	return state;
}

static bool mbr_has_license(const uint8_t mbr[MBR_LICENSE_BYTES])
{
	for (size_t i = 0; i < MBR_LICENSE_KEY_END; i++)
		if (mbr[i])
			return true;
	return false;
}

static int stage_mbr(uint8_t out[MBR_LICENSE_BYTES], bool *staged,
		     const uint8_t last[MBR_LICENSE_BYTES], bool has_last)
{
	*staged = false;
	int fd = open(RAM_DISK, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	if (fd < 0)
		return 0;
	ssize_t n = pread(fd, out, MBR_LICENSE_BYTES, 0);
	close(fd);
	if (n != MBR_LICENSE_BYTES || !mbr_has_license(out))
		return 0;
	if (has_last && !memcmp(out, last, MBR_LICENSE_BYTES))
		return 0;
	if (!has_last) {
		uint8_t saved[MBR_LICENSE_BYTES];
		int prev = open(MBR_FILE, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
		if (prev >= 0) {
			ssize_t sn = read(prev, saved, sizeof(saved));
			close(prev);
			if (sn == MBR_LICENSE_BYTES && !memcmp(out, saved, MBR_LICENSE_BYTES)) {
				*staged = true;
				return 0;
			}
		}
	}
	if (atomic_write(MBR_FILE, out, MBR_LICENSE_BYTES, 0600))
		return -1;
	*staged = true;
	return 0;
}

static int flush_state(int volume, bool force_clock)
{
	static unsigned count;
	static time_t last_saved_clock;
	static uint8_t last_mbr[MBR_LICENSE_BYTES];
	static bool has_last_mbr;
	char status[256];
	/* Watch each directory before reading it, including newly moved trees. */
	int next = inotify_init1(IN_CLOEXEC);
	if (next < 0)
		return -1;
	if (notify_fd >= 0)
		close(notify_fd);
	notify_fd = next;
	disk_watch = root_watch = -1;
	int files = copy_tree(SOURCE, MOUNT "/ponros/rw", watch_dir);
	uint8_t mbr[MBR_LICENSE_BYTES];
	bool mbr_staged = false;
	if (stage_mbr(mbr, &mbr_staged, last_mbr, has_last_mbr))
		files = -1;
	time_t now = time(NULL);
	bool save_clock = now >= MIN_VALID_EPOCH &&
		(force_clock || !last_saved_clock || now - last_saved_clock >= 300);
	if (save_clock) {
		char epoch[32];
		int len = snprintf(epoch, sizeof(epoch), "%lld\n", (long long)now);
		if (atomic_write(CLOCK_FILE, epoch, len, 0644))
			files = -1;
	}
	if (syncfs(volume) || files < 0)
		return -1;
	if (mbr_staged) {
		memcpy(last_mbr, mbr, sizeof(last_mbr));
		has_last_mbr = true;
	}
	if (save_clock)
		last_saved_clock = now;
	int len = snprintf(status, sizeof(status),
		"{\"mode\":\"persistent\",\"mounted\":true,\"last_sync_epoch\":%lld,"
		"\"sync_count\":%u,\"files_synced\":%d,\"ubi_vol\":\"rootfs_data\"}\n",
		(long long)time(NULL), ++count, files);
	return atomic_write("/ram/persist-status.json", status, len, 0644);
}

static long long now_ms(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return ts.tv_sec * 1000LL + ts.tv_nsec / 1000000;
}

int main(void)
{
	if (!persistent() || ubi_volume_id(DATA_VOLUME) < 0 || access("/flash/ponros/persist-ready", F_OK))
		return 0;
	sigset_t mask;
	sigemptyset(&mask);
	sigaddset(&mask, SIGUSR1);
	sigaddset(&mask, SIGTERM);
	sigaddset(&mask, SIGINT);
	if (sigprocmask(SIG_BLOCK, &mask, NULL))
		return 1;
	int signals = signalfd(-1, &mask, SFD_CLOEXEC);
	int pid = open(PIDFILE, O_WRONLY | O_CREAT | O_NOFOLLOW, 0644);
	if (signals < 0 || pid < 0 || flock(pid, LOCK_EX | LOCK_NB) ||
	    mount_state() || ensure_dir(MOUNT "/ponros") || ensure_dir(MOUNT "/ponros/rw")) {
		perror("ponros-persist-d: startup");
		return 1;
	}
	int volume = open(MOUNT, DIR_FLAGS);
	if (volume < 0 || ftruncate(pid, 0) || dprintf(pid, "%d\n", getpid()) < 0)
		return 1;

	notify_fd = -1;
	long long deadline = now_ms() + 5000, first_dirty = -1;
	bool initial = true;
	for (;;) {
		long long remaining = deadline - now_ms();
		int timeout = deadline < 0 ? -1 : remaining > 0 ? (int)remaining : 0;
		if (initial && timeout > 100)
			timeout = 100;
		struct pollfd fds[] = {{signals, POLLIN, 0}, {notify_fd, POLLIN, 0}};
		if (poll(fds, 2, timeout) < 0) {
			if (errno == EINTR)
				continue;
			return 1;
		}
		bool stop = false, urgent = false;
		if (fds[0].revents) {
			struct signalfd_siginfo info;
			if (read(signals, &info, sizeof(info)) != sizeof(info))
				return 1;
			stop = info.ssi_signo != SIGUSR1;
		} else {
			int ev = fds[1].revents ? changed() : 0;
			if (ev == 2) {
				urgent = true;
			} else if (ev) {
				long long now = now_ms();
				if (first_dirty < 0)
					first_dirty = now;
				deadline = now + 1500;
				if (deadline > first_dirty + 10000)
					deadline = first_dirty + 10000;
			}
			if (!urgent && (deadline < 0 || now_ms() < deadline) &&
			    (!initial || access(SOURCE "/store", F_OK)))
				continue;
		}
		initial = false;
		first_dirty = -1;
		int err = flush_state(volume, stop || urgent);
		if (err)
			perror("ponros-persist-d: sync");
		if (stop) {
			/* RouterOS writes the RAM disk marker after stopping us.
			 * Firmware operations also stop us and need UBIFS mounted. */
			if (!access("/ram/REBOOT", F_OK)) {
				int marker = atomic_write(MOUNT "/ponros/rw/REBOOT", "", 0, 0600);
				if (syncfs(volume) || marker) {
					perror("ponros-persist-d: REBOOT");
					err = -1;
				}
			}
			unlink(PIDFILE);
			return err ? 1 : 0;
		}
		deadline = err ? now_ms() + 5000 : -1;
	}
}
