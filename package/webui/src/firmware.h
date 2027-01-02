#pragma once
#include "webui.h"

#define FW_STAGE "/ram/upgrade.itb"
struct fw_info {
    bool valid, compatible_match, needs_resize, enough_space;
    size_t size;
    unsigned hashes;
    char sha256[65], dist[64], version[128], revision[128], board[128], compat_version[32],
        compat_message[2048];
    const char *error;
};

bool fw_inspect(const char *path, const char *compat_override, struct fw_info *info);
void fw_json(FILE *out, const struct fw_info *info);
void fw_status(FILE *out);
bool fw_read_only(void);
const char *fw_flash(const char *path, const char *expected, bool keep);
const char *fw_sync(void);
const char *fw_reset(void);
int fw_lock(void);
bool fw_options(char *body, char sha[65], bool *keep);
