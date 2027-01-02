// SPDX-License-Identifier: GPL-2.0-only
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/openat2.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "persist.h"

bool persistent(void)
{
	FILE *fp = fopen("/proc/cmdline", "r");
	char *line = NULL;
	size_t size = 0;
	bool enabled = false;

	if (!fp)
		return false;
	if (getline(&line, &size, fp) > 0) {
		const char *sep = " \t\n";
		for (char *arg = strtok(line, sep); arg; arg = strtok(NULL, sep))
			if (!strcmp(arg, "onutik.persist=1") ||
			    !strcmp(arg, "ponros.persist=1"))
				enabled = true;
	}
	free(line);
	fclose(fp);
	return enabled;
}

int ubi_volume_id(const char *volume)
{
	DIR *dir = opendir("/sys/class/ubi");
	struct dirent *entry;
	int found = -1;

	if (!dir)
		return -1;
	while ((entry = readdir(dir))) {
		char path[NAME_MAX + 8], name[NAME_MAX + 2], tail;
		int id;

		if (sscanf(entry->d_name, "ubi0_%d%c", &id, &tail) != 1 || id < 0)
			continue;
		snprintf(path, sizeof(path), "%s/name", entry->d_name);
		int fd = openat(dirfd(dir), path, O_RDONLY);
		if (fd < 0)
			continue;
		ssize_t n = read(fd, name, sizeof(name) - 1);
		close(fd);
		if (n > 0) {
			name[n] = 0;
			name[strcspn(name, "\n")] = 0;
			if (!strcmp(name, volume)) {
				found = id;
				break;
			}
		}
	}
	closedir(dir);
	return found;
}

int ensure_dir(const char *path)
{
	struct stat st;
	if (!mkdir(path, 0755))
		return 0;
	if (errno != EEXIST || lstat(path, &st) || !S_ISDIR(st.st_mode))
		return -1;
	return 0;
}

static int write_all(int fd, const char *data, size_t len)
{
	while (len) {
		ssize_t n = write(fd, data, len);
		if (n <= 0)
			return -1;
		data += n;
		len -= n;
	}
	return 0;
}

int atomic_write(const char *path, const void *data, size_t len, mode_t mode)
{
	char tmp[PATH_MAX];
	if (snprintf(tmp, sizeof(tmp), "%s.onutik-tmp", path) >= (int)sizeof(tmp))
		return -1;
	unlink(tmp);
	int fd = open(tmp, O_CREAT | O_EXCL | O_WRONLY, mode);
	if (fd < 0)
		return -1;
	int failed = write_all(fd, data, len) || fchmod(fd, mode) || fsync(fd);
	if (close(fd) || failed || rename(tmp, path)) {
		unlink(tmp);
		return -1;
	}
	return 0;
}

static bool dots(const char *name)
{
	return !strcmp(name, ".") || !strcmp(name, "..");
}

bool excluded(const char *name, bool disk)
{
	return !strncmp(name, ".onutik-tmp", 11) || !strcmp(name, "tmp") ||
		!strcmp(name, "run") || !strcmp(name, "logs") ||
		!strcmp(name, "autorun.scr") || (disk && !strcmp(name, "rc.local"));
}

static bool watched_dir(const char *name)
{
	return !strcmp(name, "disk") || !strcmp(name, "store") ||
		!strcmp(name, "cm") || !strcmp(name, "pckg");
}

/* Operate relative to open directories so links in saved state stay links. */
static int prune(int src, int dst)
{
	DIR *dir = fdopendir(dup(dst));
	struct dirent *entry;
	int result = -1;
	if (!dir)
		return -1;
	while ((errno = 0, entry = readdir(dir))) {
		const char *name = entry->d_name;
		struct stat st;
		if (dots(name))
			continue;
		if (src >= 0) {
			if (!fstatat(src, name, &st, AT_SYMLINK_NOFOLLOW))
				continue;
			if (errno != ENOENT)
				goto out;
		}
		if (fstatat(dst, name, &st, AT_SYMLINK_NOFOLLOW))
			goto out;
		if (S_ISDIR(st.st_mode)) {
			int child = openat(dst, name, DIR_FLAGS);
			if (child < 0)
				goto out;
			int err = prune(-1, child);
			close(child);
			if (err || unlinkat(dst, name, AT_REMOVEDIR))
				goto out;
		} else if (unlinkat(dst, name, 0))
			goto out;
	}
	if (!errno)
		result = 0;
out:
	closedir(dir);
	return result;
}

static bool same_time(struct timespec a, struct timespec b)
{
	return a.tv_sec == b.tv_sec && a.tv_nsec == b.tv_nsec;
}

/* RouterOS mounts removable media below /flash/rw/disk. Resolve each
 * source entry on its parent's mount, even if a disk arrives mid-scan. */
static int open_local(int parent, const char *name, int flags)
{
	struct open_how how = { .flags = flags, .resolve = RESOLVE_NO_XDEV };
	return syscall(SYS_openat2, parent, name, &how, sizeof(how));
}

static int copy_regular(int src, int dst, const char *name, const char *tmp,
			const struct stat *st, const struct stat *old)
{
	char buf[16384], other[sizeof(buf)];
	int in = open_local(src, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
	int out = -1, result = -1;
	struct stat after;
	if (in < 0)
		return -1;
	if (old && old->st_size == st->st_size && old->st_mode == st->st_mode &&
	    same_time(old->st_mtim, st->st_mtim)) {
		int prev = openat(dst, name, O_RDONLY | O_NOFOLLOW);
		if (prev < 0)
			goto done;
		off_t offset = 0;
		while (offset < st->st_size) {
			off_t left = st->st_size - offset;
			size_t len = left > (off_t)sizeof(buf) ? sizeof(buf) : (size_t)left;
			if (pread(in, buf, len, offset) != (ssize_t)len ||
			    pread(prev, other, len, offset) != (ssize_t)len ||
			    memcmp(buf, other, len))
				break;
			offset += len;
		}
		close(prev);
		if (offset == st->st_size) {
			result = 0;
			goto done;
		}
	}
	out = openat(dst, tmp, O_CREAT | O_EXCL | O_WRONLY, 0600);
	if (out < 0)
		goto done;
	ssize_t n;
	while ((n = read(in, buf, sizeof(buf))) > 0)
		if (write_all(out, buf, n))
			goto done;
	if (n < 0 || fstat(in, &after) || after.st_ino != st->st_ino ||
	    !same_time(after.st_ctim, st->st_ctim) ||
	    fchmod(out, st->st_mode & 07777) ||
	    futimens(out, (struct timespec[]){st->st_atim, st->st_mtim}) || fsync(out))
		goto done;
	result = 1;
done:
	if (out >= 0 && close(out))
		result = -1;
	close(in);
	return result;
}

static int copy_leaf(int src, int dst, const char *name, struct stat *st, struct stat *old)
{
	/* A reserved sibling also works for NAME_MAX-length filenames. */
	const char *tmp = ".onutik-tmp";
	int changed;
	unlinkat(dst, tmp, 0);
	if (S_ISLNK(st->st_mode)) {
		char target[PATH_MAX], previous[PATH_MAX];
		ssize_t n = readlinkat(src, name, target, sizeof(target));
		if (n < 0 || n == (ssize_t)sizeof(target))
			return -1;
		if (old && readlinkat(dst, name, previous, sizeof(previous)) == n &&
		    !memcmp(target, previous, n) && same_time(st->st_mtim, old->st_mtim))
			return 0;
		target[n] = 0;
		changed = symlinkat(target, dst, tmp) ||
			utimensat(dst, tmp, (struct timespec[]){st->st_atim, st->st_mtim},
				  AT_SYMLINK_NOFOLLOW) ? -1 : 1;
	} else {
		changed = copy_regular(src, dst, name, tmp, st, old);
	}
	if (changed < 0 || (changed && renameat(dst, tmp, dst, name))) {
		unlinkat(dst, tmp, 0);
		return -1;
	}
	return changed;
}

static int walk(int src, int dst, watch_fn watch, bool root, bool disk)
{
	if (watch && watch(src, root, disk))
		return -1;
	DIR *dir = fdopendir(dup(src));
	struct dirent *entry;
	int count = 0, result = -1;
	if (!dir)
		return -1;
	while ((errno = 0, entry = readdir(dir))) {
		const char *name = entry->d_name;
		struct stat st, old;
		if (dots(name) || excluded(name, disk))
			continue;
		int entry_fd = open_local(src, name, O_PATH | O_NOFOLLOW | O_CLOEXEC);
		if (entry_fd < 0 && errno == EXDEV)
			continue;
		if (entry_fd < 0)
			goto out;
		int err = fstat(entry_fd, &st);
		close(entry_fd);
		if (err)
			goto out;
		bool directory = S_ISDIR(st.st_mode);
		if ((directory && root && watch && !watched_dir(name)) ||
		    (!directory && !S_ISREG(st.st_mode) && !S_ISLNK(st.st_mode)))
			continue;
		bool exists = !fstatat(dst, name, &old, AT_SYMLINK_NOFOLLOW);
		if (!exists && errno != ENOENT)
			goto out;
		if (exists && directory != S_ISDIR(old.st_mode)) {
			if (!directory) {
				int child = openat(dst, name, DIR_FLAGS);
				if (child < 0)
					goto out;
				int err = prune(-1, child);
				close(child);
				if (err)
					goto out;
			}
			if (unlinkat(dst, name, directory ? 0 : AT_REMOVEDIR))
				goto out;
			exists = false;
		}
		int changed;
		if (directory) {
			if (!exists && mkdirat(dst, name, 0700))
				goto out;
			int from = open_local(src, name, DIR_FLAGS);
			int to = openat(dst, name, DIR_FLAGS);
			if (from < 0 || to < 0) {
				if (from >= 0) close(from);
				if (to >= 0) close(to);
				goto out;
			}
			changed = walk(from, to, watch, false, root && !strcmp(name, "disk"));
			if (fstat(to, &old) ||
			    (old.st_mode != st.st_mode && fchmod(to, st.st_mode & 07777)) ||
			    (!same_time(st.st_mtim, old.st_mtim) &&
			     futimens(to, (struct timespec[]){st.st_atim, st.st_mtim})))
				changed = -1;
			close(from);
			close(to);
		} else {
			changed = copy_leaf(src, dst, name, &st, exists ? &old : NULL);
		}
		if (changed < 0)
			goto out;
		count += changed;
	}
	if (!errno && (!watch || !prune(src, dst)))
		result = count;
out:
	closedir(dir);
	return result;
}

int copy_tree(const char *source, const char *dest, watch_fn watch)
{
	int src = open(source, DIR_FLAGS);
	if (src < 0)
		return -1;
	int dst = open(dest, DIR_FLAGS);
	int result = -1;
	if (dst >= 0) {
		result = walk(src, dst, watch, true, false);
		close(dst);
	}
	close(src);
	return result;
}
