// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include <stdbool.h>
#include <sys/types.h>

#define MIN_VALID_EPOCH 1767225600LL
#define MBR_LICENSE_BYTES 440
#define MBR_LICENSE_KEY_END 336
#define DATA_VOLUME "rootfs_data"
#define VOLUME "ubi0:" DATA_VOLUME
#define DIR_FLAGS (O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)

bool persistent(void);
int ubi_volume_id(const char *volume);
int ensure_dir(const char *path);
int atomic_write(const char *path, const void *data, size_t len, mode_t mode);
bool excluded(const char *name, bool disk);
typedef int (*watch_fn)(int fd, bool root, bool disk);
int copy_tree(const char *source, const char *dest, watch_fn watch);
