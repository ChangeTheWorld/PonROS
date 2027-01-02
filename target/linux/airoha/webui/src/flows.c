#include "webui.h"

struct flow {
    unsigned slot, ib1, ib2, etype;
    bool wifi, l2b, bridge, peer, rx_wlan, accounted;
    unsigned bind_id;
    unsigned vlan[2];
    char src_mac[18], dst_mac[18];
    char orig[112], nat[112], eth[40];
    counter packets, bytes;
    double bps, pps;
};

static struct {
    uint32_t tuple, ms;
    counter bytes, packets;
} history[32768]; // PPE_SRAM_SIZE + PPE_DRAM_NUM_ENTRIES

static unsigned port(const struct flow *f) { return (f->ib2 >> 5) & 15; }
static bool bound(const struct flow *f) { return ((f->ib1 >> 28) & 3) == 2; }

static bool valid_mac(const char *mac) {
    for (int i = 0; i < 17; i++)
        if (i % 3 == 2 ? mac[i] != ':' : !isxdigit((unsigned char)mac[i]))
            return false;
    return true;
}

static bool parse_flow(char *line, struct flow *f, uint32_t ms) {
    char state[8], type[8];
    char *orig = strstr(line, " orig="), *nat = strstr(line, " new="), *eth = strstr(line, " eth="),
         *info = strstr(line, " ib1=");
    if (!eth || !info || sscanf(line, "%x %7s %7s", &f->slot, state, type) != 3 ||
        f->slot >= COUNT(history))
        return false;
    if (sscanf(eth, " eth=%39s etype=%x", f->eth, &f->etype) != 2 ||
        sscanf(info, " ib1=%x ib2=%x packets=%llu bytes=%llu", &f->ib1, &f->ib2, &f->packets,
               &f->bytes) != 4)
        return false;
    unsigned s = (f->ib1 >> 28) & 3;
    if ((s != 1 && s != 2) || strcmp(state, s == 2 ? "BND" : "UNB"))
        return false;
    f->wifi = bound(f) && (strstr(info, " wifi=1") || port(f) == 7 || port(f) == 3);
    f->l2b = !strcmp(type, "L2B");
    f->bridge = f->l2b || strstr(info, " l2=1");
    f->peer = f->bridge && strstr(info, " wifi_peer=1");
    f->rx_wlan = strstr(info, " rx_wlan=1");
    f->accounted = !strstr(info, " accounted=0");
    f->wifi |= f->rx_wlan || f->peer;
    const char *id = strstr(info, " bind_id=");
    if (id && sscanf(id, " bind_id=%u", &f->bind_id) != 1)
        return false;
    if (f->l2b != (((f->ib1 >> 25) & 7) == 2))
        return false;
    if (f->bridge) {
        // Native L2B has no IP tuple. Linux 7.4 keeps the original five-tuple.
        int end = 0;
        if ((f->l2b && (orig || nat)) || (!f->l2b && !orig) ||
            sscanf(eth, " eth=%17[0-9a-fA-F:]->%17[0-9a-fA-F:] etype=%*4x data=%*8x vlan=%5u,%5u%n",
                   f->src_mac, f->dst_mac, &f->vlan[0], &f->vlan[1], &end) != 4 ||
            eth + end != info || f->vlan[0] > UINT16_MAX || f->vlan[1] > UINT16_MAX ||
            !valid_mac(f->src_mac) || !valid_mac(f->dst_mac))
            return false;
    }
    if (orig)
        sscanf(orig, " orig=%111s", f->orig);
    if (nat)
        sscanf(nat, " new=%111s", f->nat);
    uint32_t key = 2166136261u ^ (f->ib1 >> 25);
    if (f->bridge && !f->l2b && !strstr(f->orig, "->"))
        return false;
    if (f->bridge && !strcmp(f->orig, f->nat))
        f->nat[0] = 0;
    // A recycled slot can keep its tuple but change direction, lease or redirect.
    const char *parts[] = {f->orig, f->nat, f->eth};
    for (size_t i = 0; i < COUNT(parts); i++) {
        for (const char *p = parts[i]; *p; p++)
            key = (key ^ (unsigned char)*p) * 16777619u;
    }
    key ^= f->ib2 ^ f->etype ^ f->bind_id ^ (f->vlan[0] << 16) ^ f->vlan[1];
    key = key * 16777619u + f->rx_wlan * 4 + f->bridge * 2 + f->accounted;
    typeof(*history) *old = &history[f->slot];
    uint32_t dt = ms - old->ms;
    if (f->accounted && old->tuple == key && dt && dt < 60000) {
        f->bps = delta(f->bytes, old->bytes) * 8000.0 / dt;
        f->pps = delta(f->packets, old->packets) * 1000.0 / dt;
    }
    *old = (typeof(*history)){key, ms, f->bytes, f->packets};
    return true;
}

static int rank_flow(const void *a, const void *b) {
    const struct flow *x = a, *y = b;
    if (bound(x) != bound(y))
        return bound(y) - bound(x);
    if (x->bps != y->bps)
        return x->bps > y->bps ? -1 : 1;
    if (x->bytes != y->bytes)
        return x->bytes > y->bytes ? -1 : 1;
    return (int)x->slot - (int)y->slot;
}

static struct flow top[256];
static size_t count;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned unbound, wifi, bound_count, pon_count, ipv4, ipv6, bridges, peers;
static counter sampled;
static bool available;

// Keep the lowest-ranked retained entry at the root while scanning all slots.
static void retain(struct flow f) {
    if (count < COUNT(top)) {
        size_t i = count++;
        while (i && rank_flow(&f, &top[(i - 1) / 2]) > 0) {
            top[i] = top[(i - 1) / 2];
            i = (i - 1) / 2;
        }
        top[i] = f;
    } else if (rank_flow(&f, top) < 0) {
        size_t i = 0;
        while (2 * i + 1 < count) {
            size_t child = 2 * i + 1;
            if (child + 1 < count && rank_flow(&top[child + 1], &top[child]) > 0)
                child++;
            if (rank_flow(&f, &top[child]) >= 0)
                break;
            top[i] = top[child];
            i = child;
        }
        top[i] = f;
    }
}

static void scan(void) {
    counter ms = now_ms();
    if (sampled && ms - sampled < 1000)
        return;
    sampled = ms;
    count = unbound = wifi = bound_count = pon_count = 0;
    ipv4 = ipv6 = bridges = peers = 0;
    FILE *file = fopen(PPE "entries", "r");
    if (!file)
        file = fopen(PPE "bind", "r");
    available = file != NULL;
    if (!file)
        return;
    char line[768];
    while (fgets(line, sizeof(line), file)) {
        struct flow f = {0};
        if (!parse_flow(line, &f, ms))
            continue;
        if (bound(&f)) {
            bound_count++;
            pon_count += port(&f) == 2;
            wifi += f.wifi;
            bridges += f.bridge;
            peers += f.peer;
            if (!f.l2b) {
                if (((f.ib1 >> 25) & 7) >= 4)
                    ipv6++;
                else
                    ipv4++;
            }
        } else
            unbound++;
        retain(f);
    }
    fclose(file);
    qsort(top, count, sizeof(*top), rank_flow);
}

int pon_flows(void) {
    pthread_mutex_lock(&lock);
    scan();
    int result = available ? (int)pon_count : -1;
    pthread_mutex_unlock(&lock);
    return result;
}

static const char *ports[] = {"CDM1", "GDM1", "GDM2", "GDM3", "PPE1", "CDM2", "CDM3", "CDM4",
                              "PPE2", "GDM4", "CDM5", "P11",  "P12",  "P13",  "P14",  "Drop"};
static char interfaces[8][32];

void init_ports(void) {
    for (size_t i = 0; i < COUNT(interfaces); i++) {
        char node[128], path[160], status[16];
        if (i >= 6)
            snprintf(node, sizeof(node), DT "soc/ethernet@1fb50000/ethernet@%d", i == 6 ? 4 : 2);
        else
            snprintf(node, sizeof(node), DT "soc/switch@1fb58000/ports/port@%zu", i);
        snprintf(path, sizeof(path), "%s/status", node);
        FILE *file = fopen(path, "r");
        if (file) {
            bool enabled = fgets(status, sizeof(status), file) &&
                           (!strcmp(status, "okay") || !strcmp(status, "ok"));
            fclose(file);
            if (!enabled)
                continue;
        }
        snprintf(path, sizeof(path), "%s/ros-name", node);
        file = fopen(path, "r");
        if (!file)
            continue;
        if (!fgets(interfaces[i], sizeof(interfaces[i]), file))
            interfaces[i][0] = 0;
        fclose(file);
    }
}

void ethernet_ports(FILE *out) {
    fputs(",\"ethernet\":{\"gdm1\":[", out);
    bool first = true;
    for (int i = 0; i < 6; i++) {
        if (!*interfaces[i])
            continue;
        if (!first)
            fputc(',', out);
        quote(out, interfaces[i]);
        first = false;
    }
    fputc(']', out);
    if (!strcmp(interfaces[7], "pon1") || !access(SYSFS "class/net/pon1", F_OK) ||
        !access(SYSFS "class/net/eth0/xpon", F_OK) || !access(SYSFS "class/net/gdm2/xpon", F_OK))
        fputs(",\"gdm2\":\"pon1\"", out);
    fputs(",\"gdm4\":", out);
    if (*interfaces[6])
        quote(out, interfaces[6]);
    else
        fputs("null", out);
    fputc('}', out);
}

static const char *egress(const struct flow *f) {
    if (port(f) == 2)
        return "pon1";
    if (port(f) == 9)
        return *interfaces[6] ? interfaces[6] : "GDM4";
    if (port(f) == 1) {
        for (int i = 0; i < 6; i++)
            if ((f->etype & 0x7fff) == (1u << i) && *interfaces[i])
                return interfaces[i];
        switch (f->etype & 0x7fff) {
        case 4:
            return "ether2";
        case 8:
            return "ether3";
        case 16:
            return "ether4";
        case 0x0800:
            return "ether1";
        default:
            return "DSA";
        }
    }
    return ports[port(f)];
}

static void endpoint(FILE *out, const char *value) {
    char addr[INET6_ADDRSTRLEN];
    unsigned char raw[16];
    if (strspn(value, "0123456789ABCDEFabcdef") == 32 && (value[32] == 0 || value[32] == ':')) {
        for (int i = 0; i < 16; i++)
            sscanf(value + 2 * i, "%2hhx", &raw[i]);
        inet_ntop(AF_INET6, raw, addr, sizeof(addr));
        fprintf(out, "\"[%s]%s\"", addr, value + 32);
        return;
    }
    size_t colons = 0;
    const char *last = NULL;
    for (const char *p = value; *p; p++) {
        if (*p == ':') {
            colons++;
            last = p;
        }
    }
    if (colons == 8 && last && (size_t)(last - value) < sizeof(addr)) {
        char ip[INET6_ADDRSTRLEN];
        memcpy(ip, value, (size_t)(last - value));
        ip[last - value] = 0;
        if (inet_pton(AF_INET6, ip, raw) == 1) {
            inet_ntop(AF_INET6, raw, addr, sizeof(addr));
            fprintf(out, "\"[%s]%s\"", addr, last);
            return;
        }
    }
    quote(out, value);
}

static void emit(FILE *out, const struct flow *f) {
    char src[112];
    strcpy(src, f->orig);
    char *dst = strstr(src, "->");
    if (dst) {
        *dst = 0;
        dst += 2;
    } else
        dst = "";
    char *to = strstr(f->eth, "->");
    const char *dmac = to ? to + 2 : "";
    char nsrc[112] = "";
    const char *ndst = "";
    if (*f->nat) {
        strcpy(nsrc, f->nat);
        char *p = strstr(nsrc, "->");
        if (p) {
            *p = 0;
            ndst = p + 2;
        }
    }
    bool snat = *nsrc && strcmp(src, nsrc);
    bool dnat = *ndst && strcmp(dst, ndst);
    unsigned type = (f->ib1 >> 25) & 7;
    fprintf(out,
            "{\"slot\":%u,\"state\":\"%s\",\"proto\":\"%s\",\"family\":\"%s\",\"pse_port\":\"%s\","
            "\"nbq\":%u,\"egress\":",
            f->slot, bound(f) ? "BND" : "UNB",
            f->l2b                  ? "L2B"
            : (f->ib1 & (1u << 30)) ? "UDP"
                                    : "TCP",
            type >= 4   ? "IPv6"
            : f->l2b    ? "L2B"
                        : "IPv4",
            ports[port(f)], f->ib2 & 31);
    if (f->wifi && (port(f) == 7 || port(f) == 3)) {
        bool wed = port(f) == 3;
        // 7.4 uses NBQ = band * 2 + queue. The older driver exports the band directly.
        unsigned wed_band = f->bind_id ? (f->ib2 >> 1) & 1 : f->ib2 & 1;
        unsigned band = wed ? wed_band : (f->etype >> 11) & 1;
        unsigned wcid = wed ? (f->etype >> 6) & 255 : f->etype & 2047;
        fprintf(out, "\"Wi-Fi %s (WCID %u)\"", band ? "5G" : "2.4G", wcid);
        fprintf(out, ",\"wcid\":%u", wcid);
    } else
        quote(out, egress(f));
    fprintf(out, ",\"wifi\":%s", f->wifi ? "true" : "false");
    fprintf(out, ",\"l2\":%s,\"wifi_peer\":%s,\"rx_wlan\":%s,\"accounted\":%s",
            f->bridge ? "true" : "false", f->peer ? "true" : "false",
            f->rx_wlan ? "true" : "false", f->accounted ? "true" : "false");
    if (f->bridge && !f->l2b) {
        fputs(",\"src_mac\":", out);
        quote(out, f->src_mac);
        fputs(",\"dst_mac\":", out);
        quote(out, f->dst_mac);
    }
    if (f->l2b) {
        bridge_endpoint(out, "src", f->src_mac);
        bridge_endpoint(out, "dst", f->dst_mac);
        fprintf(out, ",\"vlan\":[%u,%u]", f->vlan[0], f->vlan[1]);
    } else {
        fputs(",\"src\":", out);
        endpoint(out, src);
        fputs(",\"dst\":", out);
        endpoint(out, dst);
    }
    fputs(",\"nat\":", out);
    quote(out, f->nat);
    fputs(",\"eth\":", out);
    quote(out, f->eth);
    if (f->accounted)
        fprintf(out, ",\"packets\":%llu,\"bytes\":%llu,\"rate_bps\":%.0f,\"pps\":%.2f,",
                f->packets, f->bytes, f->bps, f->pps);
    else
        fputs(",\"packets\":null,\"bytes\":null,\"rate_bps\":null,\"pps\":null,", out);
    if (f->l2b) {
        fputs("\"client_mac\":", out);
        quote(out, f->dst_mac);
    } else if (f->rx_wlan)
        client_info(out, src, f->src_mac, "");
    else if (snat)
        client_info(out, src, "", "");
    else if (dnat)
        client_info(out, ndst, dmac, "");
    else if (port(f) == 2)
        client_info(out, src, "", "");
    else if (port(f) == 3 || port(f) == 7)
        client_info(out, dst, dmac, "");
    else
        client_info(out, dst, dmac, src);
    fputc('}', out);
}

void flows(FILE *out, const char *auth) {
    if ((getenv("PON_BACKEND") && !strcmp(getenv("PON_BACKEND"), "zte")) || (!access(SYSFS "kernel/debug/zx279133-flows-19000000.ethernet", F_OK) && access(PPE, F_OK))) {
        fputs("{\"available\":true,\"platform\":\"zte\",\"bound\":0,\"unbound\":0,\"wifi\":0,\"entries\":[]}", out); return;
    }
    pthread_mutex_lock(&lock);
    scan();
    refresh_clients(auth);
    fprintf(out, "{\"available\":%s,\"bound\":%u,\"unbound\":%u,\"wifi\":%u,",
            available ? "true" : "false", bound_count, unbound, wifi);
    fprintf(out, "\"ipv4\":%u,\"ipv6\":%u,\"l2\":%u,\"wifi_peer\":%u,\"entries\":[",
            ipv4, ipv6, bridges, peers);
    for (size_t i = 0; i < count; i++) {
        if (i)
            fputc(',', out);
        emit(out, &top[i]);
    }
    fputs("]}", out);
    pthread_mutex_unlock(&lock);
}
