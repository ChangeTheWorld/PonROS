#include "firmware.h"
#include "firmware_hash.h"
#include <dirent.h>
#include <limits.h>
#include <mntent.h>
#include <mtd/ubi-user.h>
#include <mtd/mtd-user.h>
#include <signal.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/utsname.h>

#define MIB (1024u * 1024u)
#define MOUNT "/ram/persist"
#define CONFIG MOUNT "/onutik"
#define LEGACY_CONFIG MOUNT "/ponros"
#define BACKUP "/ram/onutik-upgrade-bak"
#define STATUS "/ram/persist-status.json"
#define VOLUME "ubi0:rootfs_data"
#define SYS SYSFS "class/ubi/"
#define CHUNK (128 * 1024)

// Index only bounded references into the input. Reject duplicate sibling keys.
struct node {
    struct node *parent;
    const char *name;
    const byte *data;
    size_t len;
    char kind;
    bool checked;
};
struct tree {
    size_t count;
    struct node nodes[1024];
};
static struct node *child(struct tree *t, struct node *parent, const char *key) {
    for (size_t i = 0; i < t->count; i++) {
        struct node *n = t->nodes + i;
        if (n->parent == parent && n->name && !strcmp(n->name, key))
            return n;
    }
    return NULL;
}

static struct node *add(struct tree *t, struct node *parent, const char *name, char kind) {
    if (t->count == COUNT(t->nodes) || (name && child(t, parent, name)))
        return NULL;
    struct node *n = &t->nodes[t->count++];
    *n = (struct node){.parent = parent, .name = name, .kind = kind};
    return n;
}

static size_t align4(size_t n) { return (n + 3) & ~(size_t)3; }
static bool fdt_parse(struct tree *t, const byte *p, size_t size) {
    size_t total = be32(p + 4), pos = be32(p + 8), strings = be32(p + 12), ns = be32(p + 32),
           len = be32(p + 36);
    if (be32(p) != 0xd00dfeed || total > size || total < 40 || be32(p + 20) < 17 || pos < 40 ||
        pos % 4 || pos >= total || len > total - pos || strings < 40 || strings >= total || !ns ||
        ns > total - strings || (pos < strings + ns && strings < pos + len))
        return false;
    size_t end = pos + len;
    struct node *parent = NULL;
    while (pos <= end && end - pos >= 4) {
        unsigned token = be32(p + pos);
        pos += 4;
        if (token == 1) {
            const char *name = (const char *)p + pos;
            const byte *zero = memchr(name, 0, end - pos);
            if (!zero || (!parent && (t->count || *name)) || (parent && !*name))
                return false;
            parent = add(t, parent, name, 'N');
            if (!parent)
                return false;
            pos = align4(zero - p + 1);
        } else if (token == 2) {
            if (!parent)
                return false;
            parent = parent->parent;
        } else if (token == 3) {
            if (!parent || end - pos < 8)
                return false;
            size_t bytes = be32(p + pos), off = be32(p + pos + 4);
            pos += 8;
            if (bytes > end - pos || off >= ns || !memchr(p + strings + off, 0, ns - off))
                return false;
            struct node *prop = add(t, parent, (const char *)p + strings + off, 'P');
            if (!prop)
                return false;
            prop->data = p + pos;
            prop->len = bytes;
            pos += align4(bytes);
        } else if (token == 9)
            return !parent && t->count && pos == end;
        else if (token != 4)
            return false;
    }
    return false;
}

static const char *fit_string(struct node *n) {
    if (!n || n->len < 2 || memchr(n->data, 0, n->len) != n->data + n->len - 1)
        return NULL;
    return (const char *)n->data;
}

enum { CRC = 1, SHA1 = 2, SHA256 = 4 };
static const char *check_image(struct tree *t, struct node *image, const byte *p, size_t size,
                               struct fw_info *info) {
    if (!image || image->kind != 'N')
        return "Missing FIT image";
    if (image->checked)
        return NULL;
    struct node *data = child(t, image, "data"), *pos = child(t, image, "data-position"),
                *offset = child(t, image, "data-offset"), *length = child(t, image, "data-size");
    const byte *payload;
    size_t len;
    if (data) {
        if (!data->len || pos || offset || length)
            return "Invalid inline FIT data";
        payload = data->data;
        len = data->len;
    } else {
        size_t base = align4(be32(p + 4));
        if (!!pos == !!offset || (pos ? pos : offset)->len != 4 || !length || length->len != 4)
            return "Missing FIT data";
        uint64_t start = pos ? be32(pos->data) : (uint64_t)base + be32(offset->data);
        len = be32(length->data);
        if (start < base || start > size || !len || len > size - start)
            return "Invalid external FIT bounds";
        payload = p + start;
    }
    for (size_t i = 0; i < t->count; i++) {
        struct node *hash = t->nodes + i;
        if (hash->parent != image || hash->kind != 'N' || strncmp(hash->name, "hash", 4))
            continue;
        const char *algo = fit_string(child(t, hash, "algo"));
        struct node *value = child(t, hash, "value");
        if (!algo || !value)
            return "Missing FIT hash value";
        byte expected[32];
        size_t bytes;
        if (!strcmp(algo, "crc32")) {
            put32(expected, ~crc_running(payload, len));
            bytes = 4;
            info->hashes |= CRC;
        } else if (!strcmp(algo, "sha1") || !strcmp(algo, "sha256")) {
            bool short_hash = !strcmp(algo, "sha1");
            digest(payload, len, short_hash, expected);
            bytes = short_hash ? 20 : 32;
            info->hashes |= short_hash ? SHA1 : SHA256;
        } else
            return "Unsupported FIT hash algorithm";
        if (value->len != bytes || memcmp(value->data, expected, bytes))
            return "FIT hash mismatch";
        image->checked = true;
    }
    return image->checked ? NULL : "Missing FIT hash";
}

static const char *check_fit(struct tree *t, const byte *p, size_t size, struct fw_info *info) {
    if (!fdt_parse(t, p, size))
        return "Invalid FIT structure";
    struct node *images = child(t, t->nodes, "images"),
                *configs = child(t, t->nodes, "configurations");
    if (!images || !configs)
        return "Missing FIT images or configurations";
    struct node *def = child(t, configs, "default");
    const char *name = def ? fit_string(def) : "config-1";
    struct node *config = name ? child(t, configs, name) : NULL;
    if (!config)
        return "Missing default FIT configuration";
    const char *keys[] = {"kernel", "fdt", "ramdisk", "loadables"};
    for (size_t i = 0; i < COUNT(keys); i++) {
        struct node *ref = child(t, config, keys[i]);
        if (i >= 2 && !ref)
            continue;
        if (!ref || !ref->len || ref->data[ref->len - 1] || (i != 3 && !fit_string(ref)))
            return "Invalid FIT image reference";
        for (size_t at = 0; at < ref->len; at += strlen(name) + 1) {
            name = (const char *)ref->data + at;
            const char *err = check_image(t, child(t, images, name), p, size, info);
            if (err)
                return err;
        }
    }
    return NULL;
}

// Parse a private, NUL-terminated copy in place. Only string values are
// eligible for device matching, even inside an otherwise valid JSON document.
static void spaces(char **s) { *s += strspn(*s, " \n\r\t"); }
static char *json_string(char **s) {
    if (**s != '"')
        return NULL;
    char *start = ++*s, *out = start;
    while (**s != '"') {
        unsigned char c = **s;
        if (c < 32)
            return NULL;
        (*s)++;
        if (c != '\\') {
            *out++ = c;
            continue;
        }
        char escape = **s;
        if (!escape)
            return NULL;
        (*s)++;
        const char *escapes = "\"\\/bfnrt", *match = strchr(escapes, escape);
        if (match) {
            *out++ = "\"\\/\b\f\n\r\t"[match - escapes];
            continue;
        }
        if (escape != 'u' || strspn(*s, "abcdefABCDEF0123456789") < 4)
            return NULL;
        unsigned u;
        sscanf(*s, "%4x", &u);
        *s += 4;
        if (!u || (u >= 0xd800 && u <= 0xdfff))
            return NULL;
        if (u < 128)
            *out++ = u;
        else {
            if (u >= 2048) {
                *out++ = 0xe0 | (u >> 12);
                *out++ = 0x80 | ((u >> 6) & 63);
            } else
                *out++ = 0xc0 | (u >> 6);
            *out++ = 0x80 | (u & 63);
        }
    }
    (*s)++;
    *out = 0;
    return start;
}

static bool json_value(struct tree *t, struct node *parent, const char *name, char **s, int depth) {
    spaces(s);
    char kind = **s;
    if (depth > 16 || !kind)
        return false;
    struct node *n = add(t, parent, name, kind);
    if (!n)
        return false;
    if (kind == '"') {
        n->data = (byte *)json_string(s);
        return n->data != NULL;
    }
    if (kind != '{' && kind != '[') {
        const char *literal = kind == 't'   ? "true"
                              : kind == 'f' ? "false"
                              : kind == 'n' ? "null"
                                            : NULL;
        if (literal) {
            if (strncmp(*s, literal, strlen(literal)))
                return false;
            *s += strlen(literal);
            return true;
        }
        char *begin = *s;
        if (**s == '-')
            (*s)++;
        if (!isdigit((unsigned char)**s))
            return false;
        if (**s == '0')
            (*s)++;
        else
            *s += strspn(*s, "0123456789");
        if (**s == '.') {
            (*s)++;
            if (!isdigit((unsigned char)**s))
                return false;
            *s += strspn(*s, "0123456789");
        }
        if (**s == 'e' || **s == 'E') {
            (*s)++;
            if (**s == '+' || **s == '-')
                (*s)++;
            if (!isdigit((unsigned char)**s))
                return false;
            *s += strspn(*s, "0123456789");
        }
        n->data = (byte *)begin;
        return true;
    }
    char end = kind == '{' ? '}' : ']';
    (*s)++;
    spaces(s);
    if (**s != end)
        for (;;) {
            char *key = NULL;
            if (kind == '{') {
                key = json_string(s);
                spaces(s);
                if (!key || **s != ':')
                    return false;
                (*s)++;
            }
            if (!json_value(t, n, key, s, depth + 1))
                return false;
            spaces(s);
            if (**s == end)
                break;
            if (**s != ',')
                return false;
            (*s)++;
            spaces(s);
        }
    (*s)++;
    return true;
}

static bool json_parse(struct tree *t, char *s) {
    t->count = 0;
    if (!json_value(t, NULL, NULL, &s, 0))
        return false;
    spaces(&s);
    return !*s && t->nodes->kind == '{';
}

bool fw_options(char *body, char sha[65], bool *keep) {
    struct tree *t = malloc(sizeof(*t));
    bool ok = false;
    if (t && json_parse(t, body) && t->count == (keep ? 3u : 2u)) {
        struct node *hash = child(t, t->nodes, "sha256"), *flag = child(t, t->nodes, "keep_config");
        if (hash && hash->kind == '"' &&
            (!keep || (flag && (flag->kind == 't' || flag->kind == 'f')))) {
            const char *s = (const char *)hash->data;
            if (strlen(s) == 64 && strspn(s, "abcdefABCDEF0123456789") == 64) {
                strcpy(sha, s);
                if (keep)
                    *keep = flag->kind == 't';
                ok = true;
            }
        }
    }
    free(t);
    return ok;
}

static size_t read_text(const char *path, char *buf, size_t cap) {
    FILE *fp = fopen(path, "r");
    size_t len = fp ? fread(buf, 1, cap - 1, fp) : 0;
    if (fp)
        fclose(fp);
    buf[len] = 0;
    return len;
}

static bool field(struct tree *t, struct node *obj, const char *key, char *dest, size_t cap) {
    struct node *n = child(t, obj, key);
    if (!n)
        return true;
    if (n->kind != '"' || strlen((const char *)n->data) >= cap)
        return false;
    strcpy(dest, (const char *)n->data);
    return true;
}
#define FIELD(obj, key) field(t, obj, #key, info->key, sizeof(info->key))
static bool metadata(struct tree *t, char *s, const char *override, struct fw_info *info) {
    if (!json_parse(t, s))
        return false;
    struct node *root = t->nodes, *v = child(t, root, "version"),
                *devices = child(t, root, "new_supported_devices");
    if (!devices)
        devices = child(t, root, "supported_devices");
    if (!v || v->kind != '{' || !devices || devices->kind != '[' || !FIELD(v, dist) ||
        !FIELD(v, version) || !FIELD(v, revision) || !FIELD(v, board) ||
        !FIELD(root, compat_version) || !FIELD(root, compat_message) || !*info->dist)
        return false;
    char list[4096];
    size_t len = override ? strlen(override) : read_text(DT "compatible", list, sizeof(list));
    const char *values = override ? override : list;
    for (size_t i = 0; i < t->count; i++) {
        struct node *n = t->nodes + i;
        if (n->parent != devices)
            continue;
        if (n->kind != '"')
            return false;
        for (size_t j = 0; j < len; j += strlen(values + j) + 1)
            if (values[j] && !strcmp(values + j, (const char *)n->data))
                info->compatible_match = true;
    }
    return true;
}

struct volume {
    int id;
    counter blocks, data;
};
struct layout {
    bool fip, factory, fit_written, split;
    int kernel_mtd, ubi_mtd;
    counter leb, avail;
    struct volume fit, root, rootfs;
};
static bool sysfs_number(const char *path, unsigned long *value);
static bool attribute(int id, const char *key, char *buf, size_t cap) {
    char path[128];
    if (id < 0)
        snprintf(path, sizeof(path), SYS "ubi0/%s", key);
    else
        snprintf(path, sizeof(path), SYS "ubi0_%d/%s", id, key);
    size_t n = read_text(path, buf, cap);
    if (!n || n == cap - 1)
        return false;
    if (buf[n - 1] == '\n')
        buf[n - 1] = 0;
    return true;
}

static bool number(int id, const char *key, counter *value) {
    char text[32];
    if (!attribute(id, key, text, sizeof(text)) || !*text || text[strspn(text, "0123456789")])
        return false;
    errno = 0;
    *value = strtoull(text, NULL, 10);
    return !errno;
}

static bool scan(struct layout *l) {
    *l = (struct layout){.fit.id = -1, .root.id = -1, .rootfs.id = -1,
                         .kernel_mtd = -1, .ubi_mtd = -1};
    if (!number(-1, "eraseblock_size", &l->leb) || !l->leb ||
        !number(-1, "avail_eraseblocks", &l->avail))
        return false;
    DIR *d = opendir(SYS);
    if (!d)
        return false;
    bool ok = true;
    struct dirent *e;
    while ((e = readdir(d))) {
        int id;
        char extra, name[160];
        if (sscanf(e->d_name, "ubi0_%d%c", &id, &extra) != 1 || id < 0)
            continue;
        if (!attribute(id, "name", name, sizeof(name))) {
            ok = false;
            break;
        }
        if (!strcmp(name, "fip"))
            l->fip = true;
        if (!strcmp(name, "factory"))
            l->factory = true;
        struct volume *v = !strcmp(name, "fit")           ? &l->fit
                           : !strcmp(name, "rootfs_data") ? &l->root
                           : !strcmp(name, "rootfs")       ? &l->rootfs
                                                          : NULL;
        if (!v)
            continue;
        v->id = id;
        if (!number(id, "reserved_ebs", &v->blocks) || !number(id, "data_bytes", &v->data)) {
            ok = false;
            break;
        }
    }
    closedir(d);
    return ok;
}

static bool zte_board(void) {
    char compatible[4096];
    size_t len = read_text(DT "compatible", compatible, sizeof(compatible));
    for (size_t at = 0; at < len; at += strlen(compatible + at) + 1)
        if (!strncmp(compatible + at, "zte,", 4))
            return true;
    return false;
}

static bool mtd_partition(const char *wanted, int *number, unsigned long *flags) {
    DIR *dir = opendir(SYSFS "class/mtd");
    if (!dir)
        return false;
    bool found = false;
    struct dirent *entry;
    while ((entry = readdir(dir))) {
        int id;
        char extra, name[128], path[160];
        if (sscanf(entry->d_name, "mtd%d%c", &id, &extra) != 1)
            continue;
        snprintf(path, sizeof(path), SYSFS "class/mtd/mtd%d/name", id);
        if (!read_text(path, name, sizeof(name)))
            continue;
        name[strcspn(name, "\r\n")] = 0;
        if (strcmp(name, wanted))
            continue;
        if (number)
            *number = id;
        if (flags) {
            snprintf(path, sizeof(path), SYSFS "class/mtd/mtd%d/flags", id);
            if (!sysfs_number(path, flags))
                found = false;
            else
                found = true;
        } else
            found = true;
        break;
    }
    closedir(dir);
    return found;
}

static bool split_layout(struct layout *l) {
    int kernel = -1, ubi = -1;
    if (!mtd_partition("kernel", &kernel, NULL) || !mtd_partition("ubi", &ubi, NULL))
        return false;
    l->split = true;
    l->kernel_mtd = kernel;
    l->ubi_mtd = ubi;
    return true;
}

static counter blocks(counter bytes, counter leb) { return (bytes + leb - 1) / leb; }
static counter total_blocks(const struct layout *l) {
    return l->avail + l->fit.blocks + l->root.blocks;
}

static bool transfer(int fd, byte *data, size_t len, bool writing) {
    while (len) {
        size_t n = len > CHUNK ? CHUNK : len;
        ssize_t done = writing ? write(fd, data, n) : read(fd, data, n);
        if (done < 0 && errno == EINTR)
            continue;
        if (done <= 0)
            return false;
        data += done;
        len -= done;
    }
    return true;
}


static const char *verify_split_tar(byte *data, struct fw_info *info, const char *override) {
    byte *kernel = NULL, *root = NULL;
    size_t kernel_len = 0, root_len = 0, pos = 0;
    bool metadata_seen = false;
    while (pos + 512 <= info->size && data[pos]) {
        byte *h = data + pos;
        size_t size = 0;
        for (size_t i = 0; i < 12 && h[124 + i] == ' '; i++) {}
        char size_text[13]; memcpy(size_text, h + 124, 12); size_text[12] = 0;
        size = strtoull(size_text, NULL, 8);
        char name[101]; memcpy(name, h, 100); name[100] = 0;
        pos += 512;
        if (size > info->size - pos) return "Invalid sysupgrade-tar member bounds";
        if (strstr(name, "/kernel") || !strcmp(name, "kernel")) { kernel = data + pos; kernel_len = size; }
        if (strstr(name, "/root") || !strcmp(name, "root")) { root = data + pos; root_len = size; }
        if (strstr(name, "CONTROL")) metadata_seen = true;
        pos += (size + 511) & ~511ULL;
    }
    if (!kernel || !root || kernel_len < 4 || root_len < 4)
        return "Missing sysupgrade-tar kernel or root member";
    if (be32(kernel) != 0xd00dfeed) return "Split-UBI kernel is not a FIT image";
    if (memcmp(root, "hsqs", 4)) return "Split-UBI root is not SquashFS";
    struct tree *tree = malloc(sizeof(*tree));
    if (!tree) return "Out of memory";
    const char *error = check_fit(tree, kernel, kernel_len, info);
    free(tree);
    if (error) return error;
    char compat[4096]; read_text(DT "compatible", compat, sizeof(compat));
    const char *values = override ? override : compat;
    info->compatible_match = strstr(values, "zte,g7715v5") || strstr(values, "zte,zxhn-g7715v5") ||
                             strstr((char *)data, "zte,g7715v5") || strstr((char *)data, "zte,zxhn-g7715v5");
    if (!metadata_seen) return "Missing sysupgrade-tar CONTROL metadata";
    if (info->size < 16) return "Missing fwtool trailer";
    byte *trailer = data + info->size - 16;
    size_t tsize = be32(trailer + 12);
    if (memcmp(trailer, "FWx0", 4) || trailer[8] != 1 || tsize < 24 || tsize > 32768 || tsize > info->size)
        return "Invalid fwtool trailer";
    if (crc_running(data, info->size - 16) != be32(trailer + 4)) return "fwtool CRC mismatch";
    struct tree *meta = calloc(1, sizeof(*meta));
    if (!meta) return "Out of memory";
    char *json = strndup((char *)data + info->size - tsize + 8, tsize - 24);
    bool ok = json && strlen(json) == tsize - 24 && metadata(meta, json, override, info);
    free(json); free(meta);
    return ok ? NULL : "Invalid fwtool metadata";
}

static bool split_members(byte *data, size_t size, byte **kernel, size_t *kernel_len,
                          byte **root, size_t *root_len) {
    size_t pos = 0;
    *kernel = *root = NULL;
    *kernel_len = *root_len = 0;
    while (pos + 512 <= size && data[pos]) {
        byte *header = data + pos;
        char name[101], size_text[13];
        memcpy(name, header, 100);
        name[100] = 0;
        memcpy(size_text, header + 124, 12);
        size_text[12] = 0;
        char *end;
        errno = 0;
        unsigned long long member_size = strtoull(size_text, &end, 8);
        if (errno || end == size_text || member_size > size - pos - 512)
            return false;
        pos += 512;
        if (strstr(name, "/kernel") || !strcmp(name, "kernel")) {
            *kernel = data + pos;
            *kernel_len = member_size;
        } else if (strstr(name, "/root") || !strcmp(name, "root")) {
            *root = data + pos;
            *root_len = member_size;
        }
        if (member_size > SIZE_MAX - 511 || pos > size - ((member_size + 511) & ~511ULL))
            return false;
        pos += (member_size + 511) & ~511ULL;
    }
    return *kernel && *root && *kernel_len && *root_len;
}

static const char *verify(byte *data, struct fw_info *info, const char *override) {
    size_t size = info->size;
    sha_hex(data, size, info->sha256);
    for (size_t at = 0; at + 262 <= size && at < 4096; at += 512)
        if (!memcmp(data + at + 257, "ustar", 5))
            return verify_split_tar(data, info, override);
    const byte *trailer = data + size - 16;
    size_t tsize = be32(trailer + 12);
    if (memcmp(trailer, "FWx0", 4) || trailer[8] != 1 || tsize < 24 || tsize > 32768 ||
        tsize > size)
        return "Invalid fwtool trailer";
    size_t end = size - tsize;
    struct tree *t = malloc(sizeof(*t));
    if (!t)
        return "Out of memory";
    const char *error = check_fit(t, data, end, info);
    if (!error && crc_running(data, size - 16) != be32(trailer + 4))
        error = "fwtool CRC mismatch";
    if (!error) {
        char *json = strndup((const char *)data + end + 8, tsize - 24);
        if (!json || strlen(json) != tsize - 24 || !metadata(t, json, override, info))
            error = "Invalid fwtool metadata";
        free(json);
    }
    free(t);
    return error;
}

static void release_snapshot(byte *data, size_t size) {
    if (data && size)
        munmap(data, size);
}

// Map the verified file read-only to avoid duplicating 30+ MiB images in RAM.
static byte *inspect_snapshot(const char *path, const char *override, struct fw_info *info,
                              struct layout *l) {
    *info = (struct fw_info){0};
    struct stat st;
    if (lstat(path, &st) || !S_ISREG(st.st_mode)) {
        info->error = "Expected a regular image file";
        return NULL;
    }
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    byte *data = NULL;
    if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode))
        info->error = "Cannot open regular image file";
    else {
        info->size = st.st_size;
        if (info->size < 4 * MIB || info->size > 60 * MIB)
            info->error = "Image size outside 4–60 MiB";
        else if ((data = mmap(NULL, info->size, PROT_READ, MAP_SHARED, fd, 0)) == MAP_FAILED) {
            data = NULL;
            info->error = "Out of memory";
        } else
            info->error = verify(data, info, override);
    }
    if (fd >= 0)
        close(fd);
    if (info->error) {
        release_snapshot(data, info->size);
        return NULL;
    }
    info->valid = true;
    if (!info->compatible_match)
        info->error = "Image incompatible with this board";
    bool have_layout = scan(l);
    if (zte_board() || (!l->fip && !l->factory &&
                        mtd_partition("kernel", NULL, NULL) && mtd_partition("ubi", NULL, NULL))) {
        have_layout = split_layout(l);
    }
    if (have_layout && !l->split) {
        info->needs_resize = info->size > l->fit.blocks * l->leb;
        info->enough_space =
            total_blocks(l) >= blocks(info->size, l->leb) + blocks(16 * MIB, l->leb) + 8;
    } else if (have_layout) {
        byte *kernel, *root;
        size_t kernel_size, root_size;
        if (split_members(data, info->size, &kernel, &kernel_size, &root, &root_size)) {
            counter need = blocks(root_size, l->leb);
            counter avail_all = l->avail + l->rootfs.blocks + l->root.blocks;
            info->needs_resize = l->rootfs.id < 0 || l->rootfs.blocks < need;
            info->enough_space = l->leb &&
                (!info->needs_resize || avail_all >= need + blocks(16 * MIB, l->leb));
        }
    }
    return data;
}

bool fw_inspect(const char *path, const char *override, struct fw_info *info) {
    struct layout l;
    byte *data = inspect_snapshot(path, override, info, &l);
    release_snapshot(data, info->size);
    return info->valid && info->compatible_match;
}

static const char *boolean(bool value) { return value ? "true" : "false"; }
void fw_json(FILE *out, const struct fw_info *i) {
    fprintf(out,
            "{\"ok\":%s,\"valid\":%s,\"compatible_match\":%s,\"size\":%zu,\"sha256\":\"%s\","
            "\"needs_resize\":%s,\"enough_space\":%s,\"crc32\":%s,\"sha1\":%s,\"fit_sha256\":%s",
            boolean(i->valid && i->compatible_match), boolean(i->valid),
            boolean(i->compatible_match), i->size, i->sha256, boolean(i->needs_resize),
            boolean(i->enough_space), boolean(i->hashes & CRC), boolean(i->hashes & SHA1),
            boolean(i->hashes & SHA256));
#define OUTPUT(key)                                                                                \
    fputs(",\"" #key "\":", out);                                                                  \
    quote(out, i->key)
    OUTPUT(dist);
    OUTPUT(version);
    OUTPUT(revision);
    OUTPUT(board);
    OUTPUT(compat_version);
    OUTPUT(compat_message);
    if (i->error) {
        OUTPUT(error);
    }
#undef OUTPUT
    fputc('}', out);
}

static bool sysfs_number(const char *path, unsigned long *value) {
    char buf[64], *end;
    if (!read_text(path, buf, sizeof(buf)) || !isdigit((unsigned char)buf[0]))
        return false;
    errno = 0;
    *value = strtoul(buf, &end, 0);
    return !errno && end != buf && !end[strspn(end, " \t\r\n")];
}

bool fw_read_only(void) {
    char cmdline[4096], path[128], *save;
    size_t len = read_text(PROCFS "cmdline", cmdline, sizeof(cmdline));
    if (!len || len == sizeof(cmdline) - 1)
        return true;
    for (char *arg = strtok_r(cmdline, " \t\r\n", &save); arg;
         arg = strtok_r(NULL, " \t\r\n", &save)) {
        if (!strcmp(arg, "onutik.persist=0"))
            return true;
    }
    struct layout current;
    bool single_ubi = scan(&current) && (current.fip || current.factory);
    if (zte_board() || (!single_ubi && mtd_partition("kernel", NULL, NULL) &&
                        mtd_partition("ubi", NULL, NULL))) {
        unsigned long kernel_flags, ubi_flags;
        int kernel, ubi;
        if (!mtd_partition("kernel", &kernel, &kernel_flags) ||
            !mtd_partition("ubi", &ubi, &ubi_flags) ||
            !(kernel_flags & MTD_WRITEABLE) || !(ubi_flags & MTD_WRITEABLE) ||
            access(SYSFS "class/ubi/ubi0", F_OK))
            return true;
        return false;
    }
    // Follow ubi0 to its backing partition. The bootloader is always protected.
    unsigned long mtd, flags, ro;
    if (!sysfs_number(SYS "ubi0/ro_mode", &ro) || ro ||
        !sysfs_number(SYS "ubi0/mtd_num", &mtd))
        return true;
    snprintf(path, sizeof(path), SYSFS "class/mtd/mtd%lu/flags", mtd);
    return !sysfs_number(path, &flags) || !(flags & MTD_WRITEABLE);
}

static int mounted(void) {
    FILE *fp = setmntent("/proc/mounts", "r");
    if (!fp)
        return -1;
    struct mntent entry;
    char buf[4096];
    int state = 0;
    while (getmntent_r(fp, &entry, buf, sizeof(buf))) {
        if (strcmp(entry.mnt_dir, MOUNT))
            continue;
        state = !strcmp(entry.mnt_type, "ubifs") && !strcmp(entry.mnt_fsname, VOLUME) ? 1 : -1;
        break;
    }
    if (ferror(fp) || (!state && !feof(fp)))
        state = -1;
    endmntent(fp);
    return state;
}

static void staged_json(FILE *out) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static struct stat cached;
    static struct fw_info info;
    struct stat st;
    pthread_mutex_lock(&lock);
    if (lstat(FW_STAGE, &st) || !S_ISREG(st.st_mode))
        fputs("null", out);
    else {
        if (st.st_ino != cached.st_ino || st.st_size != cached.st_size ||
            st.st_ctim.tv_sec != cached.st_ctim.tv_sec ||
            st.st_ctim.tv_nsec != cached.st_ctim.tv_nsec) {
            fw_inspect(FW_STAGE, NULL, &info);
            cached = st;
        }
        if (info.valid && info.compatible_match)
            fw_json(out, &info);
        else
            fputs("null", out);
    }
    pthread_mutex_unlock(&lock);
}

void fw_status(FILE *out) {
    struct utsname u = {0};
    uname(&u);
    char buf[4096], board[256] = "";
    fputs("{\"version\":{", out);
    FILE *fp = fopen("/flash/onutik/version.txt", "r");
    if (fp) {
        bool first = true;
        while (fgets(buf, sizeof(buf), fp)) {
            char *value = strchr(buf, '=');
            if (!value)
                continue;
            *value++ = 0;
            value[strcspn(value, "\r\n")] = 0;
            if (!strcmp(buf, "BOARD"))
                snprintf(board, sizeof(board), "%.*s", (int)sizeof(board) - 1, value);
            if (!first)
                fputc(',', out);
            first = false;
            quote(out, buf);
            fputc(':', out);
            quote(out, value);
        }
        fclose(fp);
    }
    fputs("},\"kernel\":", out);
    quote(out, u.release);
    if (!*board)
        read_text(DT "model", board, sizeof(board));
    fputs(",\"board\":", out);
    quote(out, board);
    fputs(",\"compatible\":[", out);
    size_t len = read_text(DT "compatible", buf, sizeof(buf));
    for (size_t at = 0; at < len; at += strlen(buf + at) + 1) {
        if (at)
            fputc(',', out);
        quote(out, buf + at);
    }
    bool persistent = mounted() == 1;
    fprintf(out, "],\"mode\":\"%s\",\"read_only\":%s,\"persist\":",
            persistent ? "persistent" : "ramboot", boolean(fw_read_only()));
    if (persistent && read_text(STATUS, buf, sizeof(buf)))
        fputs(buf, out);
    else
        fputs("null", out);
    struct layout l = {0};
    bool available = scan(&l);
    if (zte_board() || (!l.fip && !l.factory &&
                        mtd_partition("kernel", NULL, NULL) && mtd_partition("ubi", NULL, NULL)))
        available = split_layout(&l);
    counter img_blocks = l.split ? l.rootfs.blocks : l.fit.blocks;
    counter img_data = l.split ? l.rootfs.data : l.fit.data;
    fprintf(out,
            ",\"ubi\":{\"available\":%s,\"leb_size\":%llu,\"avail_bytes\":%llu,\"fit_bytes\":%llu,"
            "\"fit_data_bytes\":%llu,\"rootfs_data_bytes\":%llu},\"staged\":",
            boolean(available), l.leb, l.avail * l.leb, img_blocks * l.leb, img_data,
            l.root.blocks * l.leb);
    staged_json(out);
    fputc('}', out);
}

int fw_lock(void) {
    int fd = open("/ram/onutik-upgrade.lock", O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd >= 0 && flock(fd, LOCK_EX | LOCK_NB)) {
        int saved = errno;
        close(fd);
        errno = saved;
        return -1;
    }
    return fd;
}

static unsigned long sync_count(void) {
    char buf[1024];
    read_text(STATUS, buf, sizeof(buf));
    char *p = strstr(buf, "\"sync_count\":");
    return p ? strtoul(p + strlen("\"sync_count\":"), NULL, 10) : 0;
}

static int persist_pid(void) {
    char buf[128], path[64];
    if (!read_text("/ram/onutik-persist-d.pid", buf, sizeof(buf)))
        return 0;
    char *end;
    long pid = strtol(buf, &end, 10);
    if (pid <= 1 || pid > INT_MAX || end[strspn(end, "\n")])
        return -1;
    snprintf(path, sizeof(path), "/proc/%ld/comm", pid);
    if (!read_text(path, buf, sizeof(buf)))
        return errno == ENOENT ? 0 : -1;
    buf[strcspn(buf, "\n")] = 0;
    // TASK_COMM_LEN truncates the daemon name on the target kernel.
    if (strcmp(buf, "onutik-persist-") && strcmp(buf, "onutik-persist-d"))
        return -1;
    return (int)pid;
}

static const char *signal_persist(int sig, unsigned timeout, bool required) {
    int pid = persist_pid();
    if (!pid && !required)
        return NULL;
    unsigned long before = sync_count();
    if (pid <= 1 || kill(pid, sig))
        return "Cannot signal onutik-persist-d";
    counter deadline = now_ms() + timeout;
    do {
        usleep(50000);
        if (sig == SIGUSR1 ? sync_count() > before : (kill(pid, 0) < 0 && errno == ESRCH))
            return NULL;
    } while (now_ms() < deadline);
    return sig == SIGUSR1 ? "Persistence sync timed out" : "Persistence stop timed out";
}

const char *fw_sync(void) {
    if (fw_read_only())
        return "Storage is read-only";
    return signal_persist(SIGUSR1, 2000, true);
}

// A NULL destination means physical removal. Never follow links in the tree.
static bool tree_at(int src, const char *name, int dst, const char *target) {
    struct stat st;
    if (fstatat(src, name, &st, AT_SYMLINK_NOFOLLOW))
        return !target && errno == ENOENT;
    if (S_ISDIR(st.st_mode)) {
        int in = openat(src, name, O_DIRECTORY | O_RDONLY | O_NOFOLLOW);
        if (in < 0)
            return false;
        DIR *dir = fdopendir(in);
        if (!dir) {
            close(in);
            return false;
        }
        int out = -1;
        if (target && !mkdirat(dst, target, 0700))
            out = openat(dst, target, O_DIRECTORY | O_RDONLY | O_NOFOLLOW);
        bool ok = !target || out >= 0;
        while (ok) {
            errno = 0;
            struct dirent *e = readdir(dir);
            if (!e) {
                ok = !errno;
                break;
            }
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                continue;
            ok = tree_at(in, e->d_name, out, target ? e->d_name : NULL);
        }
        closedir(dir);
        if (out >= 0)
            close(out);
        if (!ok)
            return false;
        if (!target)
            return !unlinkat(src, name, AT_REMOVEDIR);
    } else if (!target)
        return !unlinkat(src, name, 0);
    else if (S_ISLNK(st.st_mode)) {
        char *link = malloc(PATH_MAX);
        if (!link)
            return false;
        ssize_t n = readlinkat(src, name, link, PATH_MAX);
        bool copied = false;
        if (n >= 0 && n < PATH_MAX) {
            link[n] = 0;
            copied = !symlinkat(link, dst, target);
        }
        free(link);
        if (!copied)
            return false;
    } else if (S_ISREG(st.st_mode)) {
        int in = openat(src, name, O_RDONLY | O_NOFOLLOW);
        if (in < 0)
            return false;
        int out = openat(dst, target, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
        byte *buf = malloc(CHUNK);
        bool ok = out >= 0 && buf;
        while (ok) {
            ssize_t n = read(in, buf, CHUNK);
            if (n <= 0) {
                ok = n == 0;
                break;
            }
            ok = transfer(out, buf, n, true);
        }
        free(buf);
        close(in);
        if (out >= 0 && close(out))
            ok = false;
        if (!ok)
            return false;
    } else
        return false;
    if (!S_ISLNK(st.st_mode) && fchmodat(dst, target, st.st_mode & 07777, 0))
        return false;
    return !utimensat(dst, target, (struct timespec[]){st.st_atim, st.st_mtim},
                      AT_SYMLINK_NOFOLLOW);
}

static bool tree(const char *src, const char *dst) { return tree_at(AT_FDCWD, src, AT_FDCWD, dst); }
static bool flush_mount(void) {
    int fd = open(MOUNT, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (fd < 0)
        return false;
    int result = syncfs(fd);
    close(fd);
    return !result;
}

const char *fw_reset(void) {
    if (fw_read_only())
        return "Storage is read-only";
    if (mounted() != 1)
        return "Persistent storage is not mounted";
    const char *error = signal_persist(SIGTERM, 3000, false);
    if (error)
        return error;
    int fd = open(CONFIG, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (fd < 0)
        return "Cannot open persistent configuration";
    bool ok = tree_at(fd, "rw", -1, NULL) && !syncfs(fd);
    close(fd);
    return ok ? NULL : "Cannot erase persistent configuration";
}

static bool named(int id, const char *expected) {
    char name[160];
    return id >= 0 && (!strcmp(expected, "fit") || !strcmp(expected, "rootfs") ||
                       !strcmp(expected, "rootfs_data")) &&
           attribute(id, "name", name, sizeof(name)) && !strcmp(name, expected);
}

// Validate existing nodes against sysfs before opening them. UBIFS mounts
// rootfs_data by name, so the only volume opened directly is fit.
static bool ensure_device(int id, const char *name, char path[64], dev_t *dev) {
    char text[64];
    unsigned maj, min;
    if (id == -1 && !name)
        strcpy(path, "/dev/ubi0");
    else {
        if (!name || !named(id, name))
            return false;
        snprintf(path, 64, "/dev/ubi0_%d", id);
    }
    if (!attribute(id, "dev", text, sizeof(text)) || sscanf(text, "%u:%u", &maj, &min) != 2)
        return false;
    *dev = makedev(maj, min);
    struct stat st;
    if (lstat(path, &st) && (errno != ENOENT || mknod(path, S_IFCHR | 0600, *dev)))
        return false;
    return !lstat(path, &st) && S_ISCHR(st.st_mode) && st.st_rdev == *dev;
}

static int ubi_open_named(int id, const char *name, int flags) {
    char path[64];
    dev_t dev;
    if (!ensure_device(id, id == -1 ? NULL : name, path, &dev))
        return -1;
    struct stat st;
    int fd = open(path, flags | O_NOFOLLOW | O_CLOEXEC);
    if (fd >= 0 && (fstat(fd, &st) || !S_ISCHR(st.st_mode) || st.st_rdev != dev ||
                    (id >= 0 && !named(id, name)))) {
        close(fd);
        return -1;
    }
    return fd;
}
static int ubi_open(int id, int flags) { return ubi_open_named(id, id == -1 ? NULL : "fit", flags); }

static bool remove_volume(int fd, int id, const char *name) {
    return id == -1 || (named(id, name) && !ioctl(fd, UBI_IOCRMVOL, &id));
}

static int create_volume(int fd, const char *name, counter bytes) {
    struct ubi_mkvol_req req = {
        .vol_id = UBI_VOL_NUM_AUTO, .alignment = 1, .bytes = bytes, .vol_type = UBI_DYNAMIC_VOLUME};
    if (!bytes || (strcmp(name, "fit") && strcmp(name, "rootfs") && strcmp(name, "rootfs_data")))
        return -1;
    req.name_len = strlen(name);
    strcpy(req.name, name);
    char path[64];
    dev_t dev;
    if (ioctl(fd, UBI_IOCMKVOL, &req) || !ensure_device(req.vol_id, name, path, &dev))
        return -1;
    return req.vol_id;
}

static const char *write_fit(struct layout *layout, byte *data, size_t size) {
    int id = layout->fit.id;
    if (id < 0)
        return "Invalid fit volume";
    int fd = ubi_open(id, O_RDWR);
    if (fd < 0)
        return "Cannot open fit volume";
    int64_t bytes = size;
    bool ok = !ioctl(fd, UBI_IOCVOLUP, &bytes) && transfer(fd, data, size, true) && !fsync(fd);
    if (close(fd) || !ok)
        return "UBI fit update failed";
    layout->fit_written = true;
    return NULL;
}

static const char *rebuild(int fd, struct layout *l, byte *data, size_t size, bool onutik,
                           bool keep, int state) {
    counter fit = blocks(size, l->leb);
    if (onutik) {
        fit = blocks(size + 4 * MIB, l->leb);
        counter minimum = blocks(32 * MIB, l->leb),
                limit = total_blocks(l) - blocks(16 * MIB, l->leb) - 8;
        if (fit < minimum)
            fit = minimum;
        if (fit > limit)
            fit = limit;
    }
    struct stat st;
    bool backup = false;
    if (keep) {
        if (!lstat(CONFIG, &st)) {
            if (!S_ISDIR(st.st_mode))
                return "Invalid configuration directory";
            if (!lstat(BACKUP, &st) || errno != ENOENT)
                return "Previous configuration backup still exists";
            if (!tree(CONFIG, BACKUP)) {
                tree(BACKUP, NULL);
                return "Configuration backup failed";
            }
            backup = true;
        } else if (errno != ENOENT)
            return "Cannot inspect configuration";
    }
    if (state) {
        sync();
        if (umount(MOUNT) && umount2(MOUNT, MNT_DETACH)) {
            if (backup)
                tree(BACKUP, NULL);
            return "Cannot unmount persistent storage";
        }
    }
    if (mounted() != 0)
        return "Cannot confirm persistent storage unmounted";
    if (!remove_volume(fd, l->root.id, "rootfs_data")) {
        if (backup)
            tree(BACKUP, NULL);
        return "Cannot remove rootfs_data";
    }
    if (!remove_volume(fd, l->fit.id, "fit"))
        return "Cannot remove fit";
    int id = create_volume(fd, "fit", fit * l->leb);
    if (id < 0)
        return "Cannot create fit";
    l->fit.id = id;
    const char *error = write_fit(l, data, size);
    if (error)
        return error;
    counter avail;
    if (!number(-1, "avail_eraseblocks", &avail) || avail < blocks(16 * MIB, l->leb) ||
        create_volume(fd, "rootfs_data", avail * l->leb) < 0)
        return "Cannot create rootfs_data";
    if (backup) {
        if (mount(VOLUME, MOUNT, "ubifs", MS_NOATIME, NULL))
            return "Cannot mount new rootfs_data";
        bool ok = tree(BACKUP, CONFIG) && flush_mount();
        if (umount(MOUNT) || !ok)
            return "Configuration restore failed";
        if (!tree(BACKUP, NULL))
            return "Cannot remove configuration backup";
    }
    return NULL;
}

static const char *migrate_legacy_config(void) {
    struct stat st;
    if (!lstat(CONFIG, &st))
        return NULL;
    if (errno != ENOENT)
        return "Cannot inspect configuration";
    if (!lstat(LEGACY_CONFIG, &st)) {
        if (!S_ISDIR(st.st_mode) || rename(LEGACY_CONFIG, CONFIG))
            return "Cannot migrate legacy configuration";
    } else if (errno != ENOENT) {
        return "Cannot inspect legacy configuration";
    }
    return NULL;
}

static const char *install(int fd, struct layout *l, struct fw_info *info, byte *data, bool keep) {
    bool onutik = !strcasecmp(info->dist, "ONUTik");
    bool resize = info->needs_resize || (!keep && !onutik);
    int state = mounted();
    if (state < 0)
        return "Unexpected persistence mount";
    char path[64];
    dev_t dev;
    if (l->root.id >= 0 && !ensure_device(l->root.id, "rootfs_data", path, &dev))
        return "Invalid rootfs_data device";
    if (l->fit.id >= 0 && !ensure_device(l->fit.id, "fit", path, &dev))
        return "Invalid fit device";

    // A stopped persistence service can leave UBIFS unmounted. Access the
    // backing configuration before a resize with preservation or a clean wipe.
    if (!state && l->root.id >= 0 && ((resize && keep) || (!resize && !keep))) {
        struct stat st;
        if ((mkdir(MOUNT, 0755) && errno != EEXIST) || lstat(MOUNT, &st) ||
            !S_ISDIR(st.st_mode) || mount(VOLUME, MOUNT, "ubifs", MS_NOATIME, NULL))
            return "Cannot mount configuration for backup or wipe";
        state = 1;
    }
	if (state) {
		const char *migration = migrate_legacy_config();
		if (migration)
			return migration;
	}
    const char *error = NULL;
    if (keep)
        error = signal_persist(SIGUSR1, 2500, false);
    if (!error && (resize || !keep))
        error = signal_persist(SIGTERM, 3000, false);
    if (error)
        return error;
    if (resize)
        return rebuild(fd, l, data, info->size, onutik, keep, state);
    if (!keep && state && (!tree(CONFIG, NULL) || !flush_mount()))
        return "Cannot erase configuration";
    return write_fit(l, data, info->size);
}

static int open_mtd_partition(int id, const char *expected, struct mtd_info_user *info) {
    char path[64], text[64];
    unsigned maj, min;
    snprintf(path, sizeof(path), SYSFS "class/mtd/mtd%d/name", id);
    if (!read_text(path, text, sizeof(text)))
        return -1;
    text[strcspn(text, "\r\n")] = 0;
    if (strcmp(text, expected))
        return -1;
    snprintf(path, sizeof(path), SYSFS "class/mtd/mtd%d/dev", id);
    if (!read_text(path, text, sizeof(text)) || sscanf(text, "%u:%u", &maj, &min) != 2)
        return -1;
    char device[64];
    snprintf(device, sizeof(device), "/dev/mtd%d", id);
    struct stat st;
    dev_t dev = makedev(maj, min);
    if (lstat(device, &st) && (errno != ENOENT || mknod(device, S_IFCHR | 0600, dev)))
        return -1;
    if (lstat(device, &st) || !S_ISCHR(st.st_mode) || st.st_rdev != dev)
        return -1;
    int fd = open(device, O_RDWR | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0 || ioctl(fd, MEMGETINFO, info)) {
        if (fd >= 0)
            close(fd);
        return -1;
    }
    return fd;
}

static const char *write_split_kernel(const struct layout *l, const byte *data, size_t size) {
    struct mtd_info_user info;
    int fd = open_mtd_partition(l->kernel_mtd, "kernel", &info);
    if (fd < 0)
        return "Cannot open kernel MTD";
    if (!info.erasesize || !info.writesize || info.writesize > info.erasesize ||
        info.erasesize % info.writesize) {
        close(fd);
        return "Invalid kernel MTD geometry";
    }
    size_t pos = 0;
    unsigned good = 0;
    byte *page = malloc(info.writesize);
    if (!page) {
        close(fd);
        return "Out of memory";
    }
    const char *error = NULL;
    for (uint64_t offset = 0; offset < info.size && pos < size; offset += info.erasesize) {
        loff_t block = offset;
        int bad = ioctl(fd, MEMGETBADBLOCK, &block);
        if (bad < 0) {
            error = "Cannot inspect kernel bad block";
            break;
        }
        if (bad)
            continue;
        struct erase_info_user erase = {.start = offset, .length = info.erasesize};
        if (ioctl(fd, MEMERASE, &erase)) {
            error = "Cannot erase kernel block";
            break;
        }
        good++;
        size_t block_pos = 0;
        while (pos < size && block_pos < info.erasesize) {
            size_t n = size - pos;
            if (n > info.writesize)
                n = info.writesize;
            memset(page, 0xff, info.writesize);
            memcpy(page, data + pos, n);
            if (pwrite(fd, page, info.writesize, offset + block_pos) !=
                (ssize_t)info.writesize) {
                error = "Cannot write kernel FIT";
                break;
            }
            pos += n;
            block_pos += info.writesize;
        }
        if (error)
            break;
    }
    if (!error && pos != size)
        error = "Kernel MTD has insufficient good blocks";
    if (!error && fsync(fd) && errno != EINVAL)
        error = "Cannot sync kernel MTD";
    free(page);
    close(fd);
    (void)good;
    return error;
}

static bool sha256_fd(int fd, size_t size, char out[65]) {
    byte *buf = malloc(CHUNK);
    if (!buf)
        return false;
    struct sha256_ctx ctx;
    sha256_init(&ctx);
    size_t rem = size;
    bool ok = true;
    while (rem) {
        size_t n = rem > CHUNK ? CHUNK : rem;
        if (!transfer(fd, buf, n, false)) {
            ok = false;
            break;
        }
        sha256_update(&ctx, buf, n);
        rem -= n;
    }
    free(buf);
    if (ok)
        sha256_final_hex(&ctx, out);
    return ok;
}

static const char *verify_split_kernel(const struct layout *l, const byte *expected, size_t size) {
    struct mtd_info_user info;
    int fd = open_mtd_partition(l->kernel_mtd, "kernel", &info);
    if (fd < 0)
        return "Cannot open kernel MTD for readback";
    byte *buf = malloc(info.erasesize);
    if (!buf) {
        close(fd);
        return "Out of memory";
    }
    struct sha256_ctx ctx;
    sha256_init(&ctx);
    size_t pos = 0;
    const char *error = NULL;
    for (uint64_t offset = 0; offset < info.size && pos < size; offset += info.erasesize) {
        loff_t block = offset;
        int bad = ioctl(fd, MEMGETBADBLOCK, &block);
        if (bad < 0) {
            error = "Cannot inspect kernel bad block";
            break;
        }
        if (bad)
            continue;
        size_t n = size - pos;
        if (n > info.erasesize)
            n = info.erasesize;
        if (pread(fd, buf, n, offset) != (ssize_t)n) {
            error = "Kernel MTD readback failed";
            break;
        }
        sha256_update(&ctx, buf, n);
        pos += n;
    }
    if (!error && pos != size)
        error = "Kernel MTD readback is short";
    if (!error) {
        char actual_hash[65], expected_hash[65];
        sha256_final_hex(&ctx, actual_hash);
        sha_hex(expected, size, expected_hash);
        if (strcasecmp(actual_hash, expected_hash))
            error = "Kernel MTD readback SHA-256 mismatch";
    }
    free(buf);
    close(fd);
    return error;
}

static const char *update_split_rootfs(int fd, struct layout *l, const byte *root, size_t size,
                                       bool keep) {
    if (!l->leb)
        return "Cannot inspect split UBI";
    counter need = blocks(size, l->leb);
    bool recreate = l->rootfs.id < 0 || l->rootfs.blocks < need;
    if (recreate) {
        counter target = blocks(size + 4 * MIB, l->leb);
        counter free_after = l->avail + l->rootfs.blocks;
        if (free_after < need + blocks(16 * MIB, l->leb))
            return "Insufficient UBI space for rootfs_data";
        if (free_after < target + blocks(16 * MIB, l->leb))
            target = need;
        if (l->rootfs.id >= 0 && !remove_volume(fd, l->rootfs.id, "rootfs"))
            return "Cannot remove rootfs";
        l->rootfs.id = create_volume(fd, "rootfs", target * l->leb);
        if (l->rootfs.id < 0)
            return "Cannot create rootfs";
        l->rootfs.blocks = target;
    }
    int rootfd = ubi_open_named(l->rootfs.id, "rootfs", O_RDWR);
    if (rootfd < 0)
        return "Cannot open rootfs volume";
    int64_t bytes = size;
    bool ok = !ioctl(rootfd, UBI_IOCVOLUP, &bytes) && transfer(rootfd, (byte *)root, size, true) &&
              !fsync(rootfd);
    if (close(rootfd) || !ok)
        return "UBI rootfs update failed";
    rootfd = ubi_open_named(l->rootfs.id, "rootfs", O_RDONLY);
    if (rootfd < 0)
        return "UBI rootfs readback open failed";
    char actual_hash[65], expected_hash[65];
    ok = sha256_fd(rootfd, size, actual_hash);
    close(rootfd);
    if (!ok)
        return "UBI rootfs readback failed";
    sha_hex(root, size, expected_hash);
    if (strcasecmp(actual_hash, expected_hash))
        return "UBI rootfs readback SHA-256 mismatch";
    (void)keep;
    return NULL;
}

static const char *wipe_split_rootfs_data(int fd, struct layout *l) {
    int state = mounted();
    if (state < 0)
        return "Unexpected persistence mount";
    if (state == 1 && (umount(MOUNT) && umount2(MOUNT, MNT_DETACH)))
        return "Cannot unmount persistent storage";
    if (mounted() != 0)
        return "Cannot confirm persistent storage unmounted";
    if (l->root.id >= 0 && !remove_volume(fd, l->root.id, "rootfs_data"))
        return "Cannot remove rootfs_data";
    l->root.id = -1;
    l->root.blocks = 0;
    number(-1, "avail_eraseblocks", &l->avail);
    return NULL;
}

static const char *recreate_split_rootfs_data(int fd, struct layout *l) {
    counter avail;
    if (!number(-1, "avail_eraseblocks", &avail) || avail < blocks(16 * MIB, l->leb))
        return "Insufficient UBI space for rootfs_data";
    int id = create_volume(fd, "rootfs_data", avail * l->leb);
    if (id < 0)
        return "Cannot recreate rootfs_data";
    l->root.id = id;
    return NULL;
}

static const char *install_split(struct layout *l, bool keep, const byte *kernel, size_t kernel_size,
                                 const byte *root,
                                 size_t root_size, const char *dist) {
    if (!l->split || l->kernel_mtd < 0 || l->ubi_mtd < 0)
        return "Invalid Split-UBI layout";
    int fd = ubi_open(-1, O_RDWR);
    if (fd < 0)
        return "Cannot open ubi0";
    bool onutik = !strcasecmp(dist, "ONUTik");
    if (!onutik)
        keep = false;
    const char *error = keep ? signal_persist(SIGUSR1, 2500, false)
                             : signal_persist(SIGTERM, 3000, false);
    if (!error && !keep)
        error = wipe_split_rootfs_data(fd, l);
    if (!error)
        error = update_split_rootfs(fd, l, root, root_size, keep);
    if (!error && !keep)
        error = recreate_split_rootfs_data(fd, l);
    if (!error)
        error = write_split_kernel(l, kernel, kernel_size);
    close(fd);
    if (error)
        return error;
    return verify_split_kernel(l, kernel, kernel_size);
}

const char *fw_flash(const char *path, const char *expected, bool keep) {
    if (fw_read_only())
        return "Storage is read-only";
    struct fw_info info;
    struct layout l = {0};
    byte *data = inspect_snapshot(path, NULL, &info, &l);
    const char *error = info.error;
    if (!error && (!info.valid || !info.compatible_match || strcasecmp(info.sha256, expected)))
        error = "Image SHA-256 mismatch";
    if (!error && l.split) {
        byte *kernel, *root;
        size_t kernel_size, root_size;
        if (!split_members(data, info.size, &kernel, &kernel_size, &root, &root_size))
            error = "Missing sysupgrade-tar kernel or root member";
        else if (kernel_size > (size_t)UINT_MAX || root_size > (size_t)UINT_MAX)
            error = "Split-UBI member is too large";
        else
            error = install_split(&l, keep, kernel, kernel_size, root, root_size,
                                  info.dist);
    } else if (!error && (!l.fip || !l.factory))
        error = "Missing ubi0 fip or factory";
    else if (!error && !info.enough_space)
        error = "Insufficient UBI space";
    if (!error && !l.split) {
        int fd = ubi_open(-1, O_RDWR);
        if (fd < 0)
            error = "Cannot open ubi0";
        else {
            error = install(fd, &l, &info, data, keep);
            close(fd);
        }
    }
    // Verify every completed fit update, even after a subsequent restore error.
    if (l.fit_written) {
        int fd = ubi_open(l.fit.id, O_RDONLY);
        char actual[65];
        if (fd < 0 || !sha256_fd(fd, info.size, actual))
            error = "UBI fit readback failed";
        else if (strcasecmp(actual, expected))
            error = "UBI fit readback SHA-256 mismatch";
        if (fd >= 0)
            close(fd);
    }
    release_snapshot(data, info.size);
    return error;
}
