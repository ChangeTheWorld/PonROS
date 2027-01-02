#include "webui.h"
#include "firmware.h"
#include <glob.h>
#include <sys/mman.h>
#include <sys/utsname.h>

#define PHY SYSFS "kernel/debug/ieee80211/"
#define MT7915 SYSFS "module/mt7915e/parameters/"
#define RESERVED DT "reserved-memory/"
#define FIRMWARE "en7581_MT7916_npu_rv32.bin"

static size_t load(const char *path, void *buf, size_t cap) {
    int fd = open(path, O_RDONLY);
    ssize_t n = fd < 0 ? 0 : read(fd, buf, cap - 1);
    if (fd >= 0)
        close(fd);
    if (n < 0)
        n = 0;
    ((char *)buf)[n] = 0;
    return n;
}

static void string_file(FILE *out, const char *path) {
    char value[256];
    load(path, value, sizeof(value));
    value[strcspn(value, "\r\n")] = 0;
    quote(out, value);
}

static void number(FILE *out, const char *path) {
    char buf[64], *end;
    load(path, buf, sizeof(buf));
    long value = strtol(buf, &end, 10);
    if (end == buf)
        fputs("null", out);
    else
        fprintf(out, "%ld", value);
}

static void bridge_settings(FILE *out) {
    fputs("\"l2_offload_enable\":", out);
    number(out, l2_control());
    fputs(",\"wifi_peer_enable\":", out);
    number(out, peer_control());
}

// Status needs only bridge counts. Telemetry also consumes the full PPE sample.
static bool ppe_stats(FILE *out, counter *bytes, counter *packets) {
    FILE *stats = fopen(PPE "stats", "r");
    char key[64];
    counter value;
    bool l2 = false, peer = false, have_bytes = false, have_packets = false;
    while (stats && fscanf(stats, "%63s %llu", key, &value) == 2) {
        if (!strcmp(key, "l2_flows"))
            l2 = true;
        else if (!strcmp(key, "wifi_peer_flows"))
            peer = true;
        else if (!bytes)
            continue;
        if (!strcmp(key, "hw_bytes")) {
            *bytes = value;
            have_bytes = true;
        }
        if (!strcmp(key, "hw_packets")) {
            *packets = value;
            have_packets = true;
        }
        fputc(',', out);
        quote(out, key);
        fprintf(out, ":%llu", value);
    }
    if (stats)
        fclose(stats);
    if (!l2)
        fputs(",\"l2_flows\":null", out);
    if (!peer)
        fputs(",\"wifi_peer_flows\":null", out);
    return have_bytes && have_packets;
}

static void ppe(FILE *out) {
    bridge_settings(out);
    fputc(',', out);
    fputs("\"offload_enable\":", out);
    number(out, PPE "offload_enable");
    fputs(",\"wifi_offload_enable\":", out);
    number(out, PPE "wifi_offload_enable");
    fputs(",\"offload_min_pkts\":", out);
    number(out, PPE "offload_min_pkts");
}
static bool zte_backend(void);
void settings(FILE *out) {
    if (zte_backend()) {
        fputs("{\"ok\":true,\"offload_enable\":", out);
        if (!access(ZTE_CTL "offload_enable", F_OK))
            number(out, ZTE_CTL "offload_enable");
        else
            fputs("1", out);
        fputc('}', out);
        return;
    }
    fputs("{\"ok\":true,", out);
    ppe(out);
    fputc('}', out);
}

static counter cells(uint32_t *data, int n) {
    counter value = 0;
    for (int i = 0; i < n; i++)
        value = value << 32 | ntohl(data[i]);
    return value;
}

static void reserved(FILE *out) {
    glob_t paths = {0};
    glob(RESERVED "*/reg", 0, NULL, &paths);
    uint32_t cell[2];
    int a = load(RESERVED "#address-cells", cell, sizeof(cell)) == 4 && ntohl(cell[0]) == 1 ? 1 : 2;
    int s = load(RESERVED "#size-cells", cell, sizeof(cell)) == 4 && ntohl(cell[0]) == 1 ? 1 : 2;
    bool comma = false;
    for (size_t i = 0; i < paths.gl_pathc; i++) {
        char *path = paths.gl_pathv[i];
        uint32_t reg[33];
        int n = load(path, reg, sizeof(reg)) / 4;
        *strrchr(path, '/') = 0;
        for (int j = 0; j + a + s <= n; j += a + s) {
            if (comma)
                fputc(',', out);
            comma = true;
            fputs("{\"name\":", out);
            quote(out, strrchr(path, '/') + 1);
            fprintf(out, ",\"address\":\"0x%llx\",\"size\":%llu}", cells(reg + j, a),
                    cells(reg + j + a, s));
        }
    }
    globfree(&paths);
}

static void config(FILE *out) {
    char key[64], value[80];
    unsigned hi[2] = {0};
    FILE *f = fopen(PPE "config", "r");
    if (!f)
        return;
    while (fscanf(f, "%63s %79s", key, value) == 2) {
        int wan = !strncmp(key, "wan", 3);
        if (strstr(key, "_mac_h"))
            hi[wan] = strtoul(value, NULL, 0);
        if (strstr(key, "_mac_lmin")) {
            unsigned lo = strtoul(value, NULL, 0), h = hi[wan];
            fprintf(out, ",\"%s_mac\":\"%02x:%02x:%02x:%02x:%02x:%02x\"", wan ? "wan" : "lan",
                    h >> 16 & 255, h >> 8 & 255, h & 255, lo >> 16 & 255, lo >> 8 & 255, lo & 255);
        }
        if (!strcmp(key, "gdm1_fwd") || !strcmp(key, "gdm4_fwd") || !strcmp(key, "lan_mac") ||
            !strcmp(key, "wan_mac") || !strcmp(key, "ifc_ports")) {
            fprintf(out, ",\"%s\":", key);
            quote(out, value);
        }
        if (!strcmp(key, "wed0") || !strcmp(key, "wed1") || !strcmp(key, "ifc_enabled") ||
            !strcmp(key, "filter_generation")) {
            if (*value && strspn(value, "0123456789") == strlen(value))
                fprintf(out, ",\"%s\":%lu", key, strtoul(value, NULL, 10));
        }
    }
    fclose(f);
}

static void module_switch(FILE *out, const char *key, const char *path) {
    char text[16];
    load(path, text, sizeof(text));
    fprintf(out, ",\"%s\":", key);
    if (text[0] == 'Y' || text[0] == '1')
        fputs("true", out);
    else if (text[0] == 'N' || text[0] == '0')
        fputs("false", out);
    else
        fputs("null", out);
}

static void temperatures(FILE *out) {
    glob_t sensors = {0}, zones = {0};
    glob(SYSFS "class/hwmon/hwmon*/temp1_input", 0, NULL, &sensors);
    glob(SYSFS "class/thermal/thermal_zone*/temp", 0, NULL, &zones);
    fputs(",\"temp_mc\":", out);
    if (zones.gl_pathc || sensors.gl_pathc)
        number(out, zones.gl_pathc ? zones.gl_pathv[0] : sensors.gl_pathv[0]);
    else
        fputs("null", out);
    fputs(",\"temperatures\":[", out);
    for (size_t i = 0; i < sensors.gl_pathc; i++) {
        char *path = sensors.gl_pathv[i];
        fprintf(out, "%s{\"temp_mc\":", i ? "," : "");
        number(out, path);
        strcpy(strrchr(path, '/') + 1, "name");
        fputs(",\"name\":", out);
        string_file(out, path);
        fputc('}', out);
    }
    fputc(']', out);
    globfree(&sensors);
    globfree(&zones);
}

static void wed_tx(FILE *out) {
    glob_t files = {0};
    glob(SYSFS "kernel/debug/wed*/txinfo", 0, NULL, &files);
    fputs(",\"wed_tx\":[", out);
    bool comma = false;
    for (size_t i = 0; i < files.gl_pathc; i++) {
        unsigned index;
        if (sscanf(files.gl_pathv[i], SYSFS "kernel/debug/wed%u/txinfo", &index) != 1)
            continue;
        FILE *f = fopen(files.gl_pathv[i], "r");
        if (!f)
            continue;
        char line[192], path[24];
        unsigned ring, count, cpu, dma;
        while (fgets(line, sizeof(line), f)) {
            if (sscanf(line, "%u %23s %*x %u %u %u", &ring, path, &count, &cpu, &dma) != 5)
                continue;
            fprintf(out, "%s{\"wed\":%u,\"ring\":%u,\"path\":", comma ? "," : "", index, ring);
            quote(out, path);
            fprintf(out, ",\"count\":%u,\"cpu_idx\":%u,\"dma_idx\":%u}", count, cpu, dma);
            comma = true;
        }
        fclose(f);
    }
    fputc(']', out);
    globfree(&files);
}

// npu_rx has scalar fields (including two on its first line) and per-band rows.
static void npu_rx(FILE *out, unsigned id) {
    char path[256], line[512];
    snprintf(path, sizeof(path), PHY "phy%u/mt76/npu_rx", id);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    fputs(",\"npu_rx\":{", out);
    bool comma = false;
    while (fgets(line, sizeof(line), f)) {
        if (!strcmp(line, "inactive\n")) {
            fputs("\"started\":0", out);
            break;
        }
        char *cursor = line, key[40], *end;
        unsigned band;
        int consumed = 0;
        bool grouped = sscanf(line, "band%u: %n", &band, &consumed) == 1 && consumed > 0;
        cursor += consumed;
        while (*cursor) {
            consumed = 0;
            if (sscanf(cursor, " %39[a-z0-9_]%*[:=] %n", key, &consumed) != 1 || !consumed)
                break;
            cursor += consumed;
            counter value = strtoull(cursor, &end, 0);
            if (end == cursor || (*end && !isspace((unsigned char)*end)))
                break;
            fprintf(out, "%s\"", comma ? "," : "");
            if (grouped)
                fprintf(out, "band%u_", band);
            fprintf(out, "%s\":%llu", key, value);
            comma = true;
            cursor = end;
        }
    }
    fputc('}', out);
    fclose(f);
}

static void radios(FILE *out, bool full) {
    glob_t list = {0};
    glob(SYSFS "class/ieee80211/phy*", 0, NULL, &list);
    glob(PHY "phy*", list.gl_pathc ? GLOB_APPEND : 0, NULL, &list);
    unsigned seen = 0;
    fputc('[', out);
    for (size_t i = 0; i < list.gl_pathc; i++) {
        const char *name = strrchr(list.gl_pathv[i], '/') + 1;
        unsigned id;
        if (sscanf(name, "phy%u", &id) != 1 || id >= 32 || (seen & (1u << id)))
            continue;
        if (seen)
            fputc(',', out);
        seen |= 1u << id;
        fprintf(out, "{\"name\":\"phy%u\"", id);
        npu_rx(out, id);
        if (full) {
            char path[256], buf[1024];
            const char *files[] = {"channel",   "band",     "width",  "aqm",
                                   "rx_queues", "stations", "chanctx"};
            for (size_t j = 0; j < COUNT(files); j++) {
                snprintf(path, sizeof(path), PHY "phy%u/%s", id, files[j]);
                if (!load(path, buf, sizeof(buf))) {
                    snprintf(path, sizeof(path), PHY "phy%u/mt76/%s", id, files[j]);
                    if (!load(path, buf, sizeof(buf)) && !strcmp(files[j], "rx_queues")) {
                        snprintf(path, sizeof(path), PHY "phy%u/mt76/rx-queues", id);
                        load(path, buf, sizeof(buf));
                    }
                    if (!buf[0])
                        continue;
                }
                size_t length = strlen(buf);
                if (length && buf[length - 1] == '\n')
                    buf[length - 1] = 0;
                fprintf(out, ",\"%s\":", files[j]);
                quote(out, buf);
                if (!strcmp(files[j], "chanctx")) {
                    char *freq = strstr(buf, "channel");
                    unsigned mhz;
                    if (freq && sscanf(freq, "channel%*[: ]%u", &mhz) == 1 && mhz >= 2400)
                        fprintf(out, ",\"frequency_mhz\":%u", mhz);
                }
                if (!strcmp(files[j], "aqm")) {
                    char *limit = strstr(buf, "fq_overlimit "),
                         *mem = strstr(buf, "fq_overmemory ");
                    if (limit && mem)
                        fprintf(out, ",\"aqm_drops\":%lu",
                                strtoul(limit + 13, NULL, 10) + strtoul(mem + 14, NULL, 10));
                }
                if (!strcmp(files[j], "stations") && isdigit((unsigned char)*buf) &&
                    strspn(buf, "0123456789") == strlen(buf))
                    fprintf(out, ",\"clients\":%lu", strtoul(buf, NULL, 10));
            }
            snprintf(path, sizeof(path), PHY "phy%u/netdev:*/stations", id);
            glob_t dirs = {0};
            glob(path, 0, NULL, &dirs);
            if (dirs.gl_pathc) {
                unsigned clients = 0;
                fputs(",\"netdevs\":[", out);
                for (size_t j = 0; j < dirs.gl_pathc; j++) {
                    const char *dev = strstr(dirs.gl_pathv[j], "/netdev:") + 8;
                    snprintf(path, sizeof(path), "%.*s", (int)strcspn(dev, "/"), dev);
                    if (j)
                        fputc(',', out);
                    quote(out, path);
                    glob_t stations = {0};
                    snprintf(path, sizeof(path), "%s/*", dirs.gl_pathv[j]);
                    glob(path, 0, NULL, &stations);
                    clients += stations.gl_pathc;
                    globfree(&stations);
                }
                fprintf(out, "],\"station_count\":%u", clients);
            }
            globfree(&dirs);
        }
        fputc('}', out);
    }
    globfree(&list);
    fputc(']', out);
}

static const char *soc = "Airoha";
static volatile uint32_t *fe, *qdma[2];
static void *map_region(int fd, unsigned addr, size_t length) {
    void *base = mmap(NULL, length, PROT_READ, MAP_SHARED, fd, addr);
    return base == MAP_FAILED ? NULL : base;
}

static void sample(FILE *out);
void init_hardware(void) {
    init_ports();
    char compatible[512];
    size_t len = load(DT "compatible", compatible, sizeof(compatible));
    if (memmem(compatible, len, "7581", 4))
        soc = "AN7581";
    else if (memmem(compatible, len, "7583", 4))
        soc = "AN7583";
    // Match the live DT before touching MMIO. an7581.dtsi declares 0x2800 FE bytes.
    uint32_t reg[13];
    if (load(DT "soc/ethernet@1fb50000/reg", reg, sizeof(reg)) >= 48 &&
        cells(reg, 2) == 0x1fb50000 && cells(reg + 2, 2) >= 0x2800 && strcmp(soc, "Airoha")) {
        int fd = open("/dev/mem", O_RDONLY | O_SYNC);
        if (fd >= 0) {
            fe = map_region(fd, 0x1fb50000, 0x4000);
            for (int i = 0; i < 2; i++) {
                unsigned base = 0x1fb54000 + i * 0x2000;
                if (cells(reg + 4 + i * 4, 2) == base && cells(reg + 6 + i * 4, 2) >= 0x2000)
                    qdma[i] = map_region(fd, base, 0x2000);
            }
            close(fd);
        }
    }
    FILE *sink = fopen("/dev/null", "w");
    if (sink) {
        sample(sink);
        fclose(sink);
    }
}


static bool zte_backend(void) {
    const char *forced = getenv("PON_BACKEND");
    return (forced && !strcmp(forced, "zte")) ||
           (!access(SYSFS "kernel/debug/zx279133-flows-19000000.ethernet", F_OK) &&
            access(PPE, F_OK)) ||
           (!access(SYSFS "kernel/debug/zx279133_wifi", F_OK) && access(PPE, F_OK));
}

static void emit_kv(FILE *out, bool *comma, const char *key, const char *value) {
    if (!*key || !*value)
        return;
    if (*comma)
        fputc(',', out);
    *comma = true;
    quote(out, key);
    fputc(':', out);
    char *end;
    unsigned long long n = strtoull(value, &end, 0);
    if (end != value && !*end)
        fprintf(out, "%llu", n);
    else
        quote(out, value);
}

static void zte_debug_object(FILE *out, const char *path) {
    FILE *f = fopen(path, "r");
    char line[512];
    bool comma = false;
    fputc('{', out);
    while (f && fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p && isspace((unsigned char)*p))
            p++;
        if (!*p || !strncmp(p, "up ", 3) || !strncmp(p, "down ", 5) ||
            !strncmp(p, "lan ", 4) || !strncmp(p, "retired ", 8))
            continue;
        if (strchr(p, '=')) {
            char *save = NULL;
            for (char *tok = strtok_r(p, " \t\r\n", &save); tok;
                 tok = strtok_r(NULL, " \t\r\n", &save)) {
                char *eq = strchr(tok, '=');
                if (!eq || eq == tok)
                    continue;
                *eq = 0;
                emit_kv(out, &comma, tok, eq + 1);
            }
            continue;
        }
        if (!strncmp(p, "host_sync ", 10)) {
            char *save = NULL;
            char *k = strtok_r(p + 10, " \t\r\n", &save);
            while (k) {
                char *v = strtok_r(NULL, " \t\r\n", &save);
                if (!v)
                    break;
                emit_kv(out, &comma, k, v);
                k = strtok_r(NULL, " \t\r\n", &save);
            }
            continue;
        }
        char key[96], value[256];
        if (sscanf(p, "%95[^:= \t]%*[ :=]%255s", key, value) == 2)
            emit_kv(out, &comma, key, value);
    }
    if (f)
        fclose(f);
    fputc('}', out);
}

static unsigned long long zte_debug_u64(const char *path, const char *want) {
    FILE *f = fopen(path, "r");
    char line[512];
    size_t klen = strlen(want);
    unsigned long long result = 0;
    while (f && fgets(line, sizeof(line), f)) {
        char *save = NULL;
        for (char *tok = strtok_r(line, " \t\r\n", &save); tok;
             tok = strtok_r(NULL, " \t\r\n", &save)) {
            if (!strncmp(tok, want, klen) && tok[klen] == '=') {
                result = strtoull(tok + klen + 1, NULL, 0);
                fclose(f);
                return result;
            }
            if (!strcmp(tok, want)) {
                char *v = strtok_r(NULL, " \t\r\n", &save);
                if (v) {
                    result = strtoull(v, NULL, 0);
                    fclose(f);
                    return result;
                }
            }
        }
    }
    if (f)
        fclose(f);
    return result;
}

struct zte_nnp_stats {
    unsigned bound, up, down, lan, pppoe, ipv4, ipv6, zcam_used, wifi, l2;
    counter hw_packets, hw_bytes, d_packets, d_bytes;
    bool have_stats;
};

static struct {
    counter packets, bytes;
    bool active;
} zte_stat_slot[1024];
static counter zte_cum_packets, zte_cum_bytes;
static bool zte_stat_primed;

static void zte_collect_nnp(struct zte_nnp_stats *st) {
    memset(st, 0, sizeof(*st));
    bool seen[COUNT(zte_stat_slot)] = {0};
    FILE *f = fopen(SYSFS "kernel/debug/zx279133-flows-19000000.ethernet", "r");
    char line[512];
    bool synth_pkts = false, synth_bytes = false;
    counter raw_pkts = 0, raw_bytes = 0;
    while (f && fgets(line, sizeof(line), f)) {
        char *p = line;
        while (*p && isspace((unsigned char)*p))
            p++;
        if (!strncmp(p, "up ", 3) || !strncmp(p, "down ", 5) || !strncmp(p, "lan ", 4)) {
            st->bound++;
            if (!strncmp(p, "up ", 3))
                st->up++;
            else if (!strncmp(p, "down ", 5))
                st->down++;
            else
                st->lan++;
            if (strstr(p, " pppoe 1"))
                st->pppoe++;
            if (strstr(p, " snat6 1") || strstr(p, " dnat6 1"))
                st->ipv6++;
            else
                st->ipv4++;
            const char *sp = strstr(p, " stat ");
            unsigned slot = 0;
            counter pkts = 0, bytes = 0;
            if (sp && sscanf(sp, " stat %u packets %llu bytes %llu", &slot, &pkts, &bytes) == 3) {
                st->have_stats = true;
                if (slot < COUNT(zte_stat_slot)) {
                    if (zte_stat_slot[slot].active && pkts >= zte_stat_slot[slot].packets &&
                        bytes >= zte_stat_slot[slot].bytes) {
                        st->d_packets += pkts - zte_stat_slot[slot].packets;
                        st->d_bytes += bytes - zte_stat_slot[slot].bytes;
                    } else if (zte_stat_primed && !zte_stat_slot[slot].active) {
                        st->d_packets += pkts;
                        st->d_bytes += bytes;
                    }
                    zte_stat_slot[slot].packets = pkts;
                    zte_stat_slot[slot].bytes = bytes;
                    zte_stat_slot[slot].active = true;
                    seen[slot] = true;
                }
            }
            continue;
        }
        const char *zc = strstr(p, "zcam_used ");
        if (zc)
            sscanf(zc, "zcam_used %u", &st->zcam_used);
        char key[64];
        counter val;
        if (sscanf(p, "%63s %llu", key, &val) == 2) {
            if (!strcmp(key, "bound_flows") && !st->bound)
                st->bound = (unsigned)val;
            else if (!strcmp(key, "hw_packets")) {
                raw_pkts = val;
                synth_pkts = true;
            } else if (!strcmp(key, "hw_bytes")) {
                raw_bytes = val;
                synth_bytes = true;
            }
        }
    }
    if (f) {
        fclose(f);
        st->have_stats = true;
    }
    for (size_t i = 0; i < COUNT(zte_stat_slot); i++)
        if (!seen[i])
            zte_stat_slot[i].active = false;
    zte_stat_primed = true;
    if (synth_pkts || synth_bytes) {
        st->d_packets = delta(raw_pkts, zte_cum_packets);
        st->d_bytes = delta(raw_bytes, zte_cum_bytes);
        zte_cum_packets = raw_pkts;
        zte_cum_bytes = raw_bytes;
    } else {
        zte_cum_packets += st->d_packets;
        zte_cum_bytes += st->d_bytes;
    }
    if (!st->zcam_used)
        st->zcam_used = st->bound;
    if (!st->ipv4 && !st->ipv6 && st->bound)
        st->ipv4 = st->bound;
    st->hw_packets = zte_cum_packets;
    st->hw_bytes = zte_cum_bytes;
    st->wifi = (unsigned)zte_debug_u64(SYSFS "kernel/debug/zx279133_wifi", "stas");
    st->l2 = (unsigned)zte_debug_u64(SYSFS "kernel/debug/zx279133-l2br", "fdb_hw");
    if (!st->l2)
        st->l2 = (unsigned)zte_debug_u64(SYSFS "kernel/debug/zx279133-l2br", "active_count");
    if (!st->l2)
        st->l2 = (unsigned)zte_debug_u64(SYSFS "kernel/debug/zx279133-l2br", "slots");
}

static void zte_status(FILE *out, const char *auth) {
    struct utsname uts;
    uname(&uts);
    struct timespec up;
    clock_gettime(CLOCK_BOOTTIME, &up);
    char model[256];
    load(DT "model", model, sizeof(model));
    model[strcspn(model, "\r\n")] = 0;
    bool nnp_ready = !access(SYSFS "kernel/debug/zx279133-flows-19000000.ethernet", F_OK) ||
                     !access(SYSFS "kernel/debug/zx279133_wifi", F_OK);
    fprintf(out, "{\"platform\":\"zte\",\"soc\":\"ZX279133\",\"read_only\":%s,\"model\":",
            fw_read_only() ? "true" : "false");
    quote(out, model[0] ? model : "ZTE ZXHN G7715V5");
    fputs(",\"hostname\":", out);
    string_file(out, PROCFS "sys/kernel/hostname");
    fputs(",\"kernel\":", out);
    quote(out, uts.release);
    fprintf(out, ",\"uptime\":%ld,\"nnp\":%s,\"npu\":%s,\"offload_enable\":", up.tv_sec,
            nnp_ready ? "true" : "false", nnp_ready ? "true" : "false");
    bool ctl_exists = !access(ZTE_CTL "offload_enable", F_OK);
    if (ctl_exists)
        number(out, ZTE_CTL "offload_enable");
    else
        fputs(nnp_ready ? "1" : "null", out);
    fprintf(out, ",\"offload_writable\":%s,\"cpu_khz\":",
            ctl_exists && !access(ZTE_CTL "offload_enable", W_OK) ? "true" : "false");
    number(out, SYSFS "devices/system/cpu/cpu0/cpufreq/scaling_cur_freq");
    temperatures(out);
    fputs(",\"ethernet\":{\"pon1\":\"eth1\",\"lan1\":\"ether0\",\"lan2\":\"ether1\",\"lan3\":\"ether2\",\"lan4\":\"ether3\"},\"flows\":",
          out);
    zte_debug_object(out, SYSFS "kernel/debug/zx279133-flows-19000000.ethernet");
    fputs(",\"wifi_woe\":", out);
    zte_debug_object(out, SYSFS "kernel/debug/zx279133_wifi");
    fputs(",\"l2br\":", out);
    zte_debug_object(out, SYSFS "kernel/debug/zx279133-l2br");
    fputs(",\"reserved\":[", out);
    reserved(out);
    fputc(']', out);
    router_info(out, auth);
    fputc('}', out);
}

void status(FILE *out, const char *auth) {
    if (zte_backend()) { zte_status(out, auth); return; }
    struct utsname uts;
    uname(&uts);
    struct timespec up;
    clock_gettime(CLOCK_BOOTTIME, &up);
    unsigned cores = 0, irqs[8] = {0};
    char line[512];
    FILE *irq = fopen("/proc/interrupts", "r");
    if (irq) {
        while (fgets(line, sizeof(line), irq))
            if (cores < COUNT(irqs) && strstr(line, "airoha-npu-wdt"))
                irqs[cores++] = strtoul(line, NULL, 10);
        fclose(irq);
    }
    fprintf(out, "{\"soc\":\"%s\",\"read_only\":%s,\"model\":", soc,
            fw_read_only() ? "true" : "false");
    string_file(out, DT "model");
    ethernet_ports(out);
    fputs(",\"hostname\":", out);
    string_file(out, "/proc/sys/kernel/hostname");
    fputs(",\"kernel\":", out);
    quote(out, uts.release);
    fprintf(out, ",\"uptime\":%ld,\"npu\":%s,\"wdt_cores\":%u,\"firmware\":", up.tv_sec,
            access(SYSFS "module/airoha_npu", F_OK) && !cores ? "false" : "true", cores);
    const char *sha = getenv("NPU_SHA256");
    quote(out, sha ? FIRMWARE : "");
    fputs(",\"sha256\":", out);
    quote(out, sha ? sha : "");
    fputs(",\"rv32\":[", out);
    for (size_t i = 0; i < COUNT(irqs); i++)
        fprintf(out, "%s{\"core\":%zu,\"watchdog_registered\":%s,\"irq\":%u}", i ? "," : "", i,
                i < cores ? "true" : "false", irqs[i]);
    fputs("],\"reserved\":[", out);
    reserved(out);
    fputs("],\"cpu_khz\":", out);
    number(out, "/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq");
    temperatures(out);
    module_switch(out, "npu_enable", MT7915 "npu_enable");
    module_switch(out, "wed_enable", MT7915 "wed_enable");
    wed_tx(out);
    fputs(",\"radios\":", out);
    radios(out, false);
    fputc(',', out);
    ppe(out);
    ppe_stats(out, NULL, NULL);
    config(out);
    router_info(out, auth);
    fputc('}', out);
}

static void cpu(FILE *out) {
    static struct ticks {
        counter total, idle, soft;
    } old[17];
    FILE *f = fopen(PROCFS "stat", "r");
    char line[512];
    size_t i = 0;
    fputs(",\"cpu\":[", out);
    while (f && i < COUNT(old) && fgets(line, sizeof(line), f) && !strncmp(line, "cpu", 3)) {
        counter v[8] = {0};
        if (sscanf(line, "%*s %llu %llu %llu %llu %llu %llu %llu %llu", v, v + 1, v + 2, v + 3,
                   v + 4, v + 5, v + 6, v + 7) < 7)
            break;
        struct ticks cur = {.idle = v[3] + v[4], .soft = v[6]};
        for (size_t j = 0; j < COUNT(v); j++)
            cur.total += v[j];
        counter elapsed = delta(cur.total, old[i].total);
        double scale = elapsed ? 100.0 / elapsed : 0;
        fprintf(out, "%s{\"busy\":%.2f,\"softirq\":%.2f}", i ? "," : "",
                delta(elapsed, delta(cur.idle, old[i].idle)) * scale,
                delta(cur.soft, old[i].soft) * scale);
        old[i++] = cur;
    }
    if (f)
        fclose(f);
    fputs("],\"memory_mb\":{", out);
    f = fopen(PROCFS "meminfo", "r");
    bool comma = false;
    while (f && fgets(line, sizeof(line), f)) {
        char key[32];
        unsigned long kb;
        if (sscanf(line, "%31[^:]: %lu", key, &kb) == 2 &&
            (!strcmp(key, "MemTotal") || !strcmp(key, "MemFree") || !strcmp(key, "MemAvailable"))) {
            fprintf(out, "%s\"%s\":%.2f", comma ? "," : "", key, kb / 1024.0);
            comma = true;
        }
    }
    if (f)
        fclose(f);
    fputc('}', out);
}

static uint32_t reg(volatile uint32_t *base, unsigned offset) { return base[offset / 4]; }

// REG_FE_GDM_{TX,RX}_OK_{PKT,BYTE}_CNT_{L,H} in airoha_regs.h.
static counter pair(volatile uint32_t *base, unsigned low, unsigned high) {
    uint32_t h, l;
    do {
        h = reg(base, high);
        l = reg(base, low);
    } while (h != reg(base, high));
    return (counter)h << 32 | l;
}

static void buffers(FILE *out) {
    // LuCI read_fe: queue, discard, shared pages and LMGR free/min registers
    // have no symbolic definitions in airoha_regs.h. P7 counts recycled frames.
    unsigned pages = reg(fe, 0x104);
    fprintf(out, ",\"pse\":{\"used\":%u,\"free\":%u,\"max\":%u,\"ports\":[", pages >> 16,
            pages & 0x7fff, reg(fe, 0x8c) & 0x7fff);
    for (int i = 0; i < 10; i++) {
        unsigned q = reg(fe, 0x150 + i * 4);
        fprintf(out, "%s{\"iq\":%u,\"oq\":%u,\"drops\":", i ? "," : "", q >> 16, q & 65535);
        if (i == 7)
            fputs("null", out);
        else
            fprintf(out, "%u", reg(fe, 0x120 + i * 4));
        fputc('}', out);
    }
    fputs("]},\"qdma\":[", out);
    for (int i = 0; i < 2; i++) {
        if (i)
            fputc(',', out);
        volatile uint32_t *q = qdma[i];
        if (!q) {
            fputs("null", out);
            continue;
        }
        unsigned total = reg(q, 0x1000) & 0x1ffff, free_desc = reg(q, 0x10f0) & 65535,
                 cfg = reg(q, 0x10a0);
        fprintf(out,
                "{\"total\":%u,\"free\":%u,\"used\":%u,\"min_free\":%u,\"wred\":%s,\"congestion_"
                "config\":%u,\"drop_enabled\":%s,\"queue_drops\":[",
                total, free_desc, total > free_desc ? total - free_desc : 0, reg(q, 0x110c) & 65535,
                cfg & (1u << 28) ? "true" : "false", cfg, cfg >> 31 ? "true" : "false");
        // REG_CNTR_CFG/VAL. Source 5 is the SQM TX drop event. Read only
        // counters already assigned by the driver, preserving its selectors.
        bool comma = false;
        for (unsigned slot = 0; slot < 32; slot++) {
            unsigned selector = reg(q, 0x400 + 8 * slot);
            if (!(selector & (1u << 31)) || ((selector >> 24) & 15) != 5)
                continue;
            fprintf(out, "%s{\"slot\":%u,\"queue\":%u,\"all_queues\":%s,\"drops\":%u}",
                    comma ? "," : "", slot, selector & 7, selector & (1u << 29) ? "true" : "false",
                    reg(q, 0x404 + 8 * slot));
            comma = true;
        }
        fputs("]}", out);
    }
    fputc(']', out);
}

struct traffic {
    counter tx, rx, tx_bytes, rx_bytes;
};
static struct traffic gdm[4], zte_net_prev;
static counter last_ms, last_bytes, last_packets;

static bool zte_read_netdev(struct traffic *tot) {
    memset(tot, 0, sizeof(*tot));
    FILE *f = fopen(PROCFS "net/dev", "r");
    if (!f)
        return false;
    char line[512];
    bool any = false;
    while (fgets(line, sizeof(line), f)) {
        char *colon = strchr(line, ':');
        if (!colon)
            continue;
        *colon = 0;
        char *name = line;
        while (*name && isspace((unsigned char)*name))
            name++;
        bool phys = (!strncmp(name, "eth", 3) && isdigit((unsigned char)name[3]) && !name[4]) ||
                    (!strncmp(name, "wifi", 4) && isdigit((unsigned char)name[4]) && !name[5]);
        if (!phys)
            continue;
        counter rb = 0, rp = 0, tb = 0, tp = 0;
        if (sscanf(colon + 1, " %llu %llu %*u %*u %*u %*u %*u %*u %llu %llu",
                   &rb, &rp, &tb, &tp) == 4) {
            tot->rx_bytes += rb;
            tot->rx += rp;
            tot->tx_bytes += tb;
            tot->tx += tp;
            any = true;
        }
    }
    fclose(f);
    return any;
}

static void sample(FILE *out) {
    if (zte_backend()) {
        counter ms = now_ms();
        double dt = last_ms ? ms - last_ms : 0;
        double mbps = dt ? 0.008 / dt : 0, kpps = dt ? 1.0 / dt : 0;
        last_ms = ms;
        struct zte_nnp_stats st;
        zte_collect_nnp(&st);
        struct traffic cur = {0};
        bool have_net = zte_read_netdev(&cur);
        counter d_rx_b = have_net && zte_net_prev.rx_bytes ? delta(cur.rx_bytes, zte_net_prev.rx_bytes) : 0;
        counter d_tx_b = have_net && zte_net_prev.tx_bytes ? delta(cur.tx_bytes, zte_net_prev.tx_bytes) : 0;
        counter d_rx_p = have_net && zte_net_prev.rx ? delta(cur.rx, zte_net_prev.rx) : 0;
        counter d_tx_p = have_net && zte_net_prev.tx ? delta(cur.tx, zte_net_prev.tx) : 0;
        if (have_net)
            zte_net_prev = cur;
        // Count forwarded packets once across ingress and egress physical ports.
        double total = (d_tx_b > d_rx_b ? d_tx_b : d_rx_b) * mbps;
        double total_kpps = (d_tx_p > d_rx_p ? d_tx_p : d_rx_p) * kpps;
        double hw = st.d_bytes * mbps;
        double hw_kpps = st.d_packets * kpps;
        if (hw > total)
            total = hw;
        if (hw_kpps > total_kpps)
            total_kpps = hw_kpps;
        fprintf(out,
                "{\"timestamp_ms\":%llu,\"platform\":\"zte\",\"mmio\":false,"
                "\"ppe\":{\"bound_flows\":%u,\"ipv4_flows\":%u,\"ipv6_flows\":%u,"
                "\"wifi_flows\":%u,\"l2_flows\":%u,\"wifi_peer_flows\":0,"
                "\"up_flows\":%u,\"down_flows\":%u,\"lan_flows\":%u,\"pppoe_flows\":%u,"
                "\"zcam_used\":%u,\"hw_bytes\":%llu,\"hw_packets\":%llu},"
                "\"gdm\":[],\"mbps\":%.4f,\"kpps\":%.4f,\"hw_mbps\":%.4f,\"hw_kpps\":%.4f,\"ratio\":",
                ms, st.bound, st.ipv4, st.ipv6, st.wifi, st.l2,
                st.up, st.down, st.lan, st.pppoe, st.zcam_used,
                st.hw_bytes, st.hw_packets, total, total_kpps, hw, hw_kpps);
        if (total > 0 && st.have_stats)
            fprintf(out, "%.2f", hw >= total ? 100.0 : 100.0 * hw / total);
        else
            fputs("null", out);
        fputs(",\"nnp\":", out);
        zte_debug_object(out, SYSFS "kernel/debug/zx279133-flows-19000000.ethernet");
        fputs(",\"wifi_woe\":", out);
        zte_debug_object(out, SYSFS "kernel/debug/zx279133_wifi");
        fputs(",\"l2br\":", out);
        zte_debug_object(out, SYSFS "kernel/debug/zx279133-l2br");
        cpu(out);
        temperatures(out);
        fputs(",\"radios\":", out);
        radios(out, true);
        fputc('}', out);
        return;
    }
    counter ms = now_ms();
    double dt = last_ms ? ms - last_ms : 0;
    double mbps = dt ? 0.008 / dt : 0, kpps = dt ? 1 / dt : 0;
    last_ms = ms;
    fprintf(out, "{\"timestamp_ms\":%llu,\"mmio\":%s,\"ppe\":{", ms, fe ? "true" : "false");
    counter bytes = 0, packets = 0;
    bridge_settings(out);
    bool have_stats = ppe_stats(out, &bytes, &packets);
    fputs("},\"gdm\":[", out);
    struct traffic sum = {0};
    const unsigned bases[] = {0x500, 0x1500, 0x1100, 0x2500};
    for (size_t i = 0; fe && i < COUNT(bases); i++) {
        volatile uint32_t *g = fe + bases[i] / 4;
        struct traffic cur = {pair(g, 0x104, 0x280), pair(g, 0x148, 0x290), pair(g, 0x10c, 0x284),
                              pair(g, 0x15c, 0x294)};
        counter tx = delta(cur.tx, gdm[i].tx), rx = delta(cur.rx, gdm[i].rx);
        counter tb = delta(cur.tx_bytes, gdm[i].tx_bytes),
                rb = delta(cur.rx_bytes, gdm[i].rx_bytes);
        sum.tx += tx;
        sum.rx += rx;
        sum.tx_bytes += tb;
        sum.rx_bytes += rb;
        counter drops =
            (counter)reg(g, 0x14c) + reg(g, 0x150) + reg(g, 0x154) + reg(g, 0x158) + reg(g, 0x168);
        fprintf(
            out,
            "%s{\"tx\":%llu,\"rx\":%llu,\"tx_bytes\":%llu,\"rx_bytes\":%llu,\"tx_drop\":%u,\"rx_"
            "drop\":%llu,\"tx_mbps\":%.4f,\"rx_mbps\":%.4f,\"tx_kpps\":%.4f,\"rx_kpps\":%.4f}",
            i ? "," : "", cur.tx, cur.rx, cur.tx_bytes, cur.rx_bytes, reg(g, 0x118), drops,
            tb * mbps, rb * mbps, tx * kpps, rx * kpps);
        gdm[i] = cur;
    }
    // Count forwarded packets once across ingress and egress GDM ports.
    double total = (sum.tx_bytes > sum.rx_bytes ? sum.tx_bytes : sum.rx_bytes) * mbps;
    double hw = delta(bytes, last_bytes) * mbps;
    fprintf(out,
            "],\"mbps\":%.4f,\"kpps\":%.4f,\"hw_mbps\":%.4f,\"hw_kpps\":%.4f,\"ratio\":", total,
            (sum.tx > sum.rx ? sum.tx : sum.rx) * kpps, hw, delta(packets, last_packets) * kpps);
    if (total && have_stats)
        fprintf(out, "%.2f", hw >= total ? 100 : 100 * hw / total);
    else
        fputs("null", out);
    last_bytes = bytes;
    last_packets = packets;
    if (fe)
        buffers(out);
    cpu(out);
    temperatures(out);
    wed_tx(out);
    fputs(",\"radios\":", out);
    radios(out, true);
    fputc('}', out);
}

void telemetry(FILE *out) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static char *snapshot;
    static size_t length;
    pthread_mutex_lock(&lock);
    if (!snapshot || now_ms() - last_ms >= 1000) {
        char *next = NULL;
        size_t size = 0;
        FILE *stream = open_memstream(&next, &size);
        if (stream) {
            sample(stream);
            bool failed = ferror(stream);
            if (fclose(stream) == 0 && !failed) {
                free(snapshot);
                snapshot = next;
                length = size;
            } else {
                free(next);
            }
        }
    }
    if (snapshot)
        fwrite(snapshot, 1, length, out);
    else
        fputs("{}", out);
    pthread_mutex_unlock(&lock);
}
