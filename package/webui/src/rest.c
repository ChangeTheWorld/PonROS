#include "webui.h"
#include "pon.h"

static bool basic(const char *auth) {
    return auth && !strncasecmp(auth, "Basic ", 6) && auth[6] && strlen(auth) < 1024 &&
           strspn(auth + 6, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+/=") ==
               strlen(auth + 6);
}

// HTTP/1.0 requests a close-delimited response even for RouterOS list resources.
char *rest_request(const char *method, const char *body, const char *path,
                   const char *auth, char *buf, size_t size) {
    if (!basic(auth))
        return NULL;
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
        return NULL;
    struct timeval limit = {.tv_usec = 600000};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &limit, sizeof(limit));
    struct sockaddr_in addr = {
        .sin_family = AF_INET, .sin_port = htons(80), .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    size_t used = 0;
    if (!connect(fd, (void *)&addr, sizeof(addr)) &&
        dprintf(fd,
                "%s /rest/%s HTTP/1.0\r\nHost: 127.0.0.1\r\nAuthorization: %s\r\nConnection: "
                "close\r\nContent-Type: application/json\r\nContent-Length: %zu\r\n\r\n%s",
                method, path, auth, strlen(body), body) > 0) {
        while (used < size - 1) {
            ssize_t n = read(fd, buf + used, size - 1 - used);
            if (n < 0) {
                used = 0;
                break;
            }
            if (!n)
                break;
            used += n;
        }
    }
    close(fd);
    buf[used] = 0;
    if (used == size - 1 || (strncmp(buf, "HTTP/1.1 2", 10) && strncmp(buf, "HTTP/1.0 2", 10)))
        return NULL;
    char *end = strstr(buf, "\r\n\r\n");
    return end ? end + 4 : NULL;
}

static char *rest(const char *path, const char *auth, char *buf, size_t size) {
    return rest_request("GET", "", path, auth, buf, size);
}

bool authorize(const char *auth) {
    char buf[4096];
    return rest("system/identity", auth, buf, sizeof(buf)) != NULL;
}

static const char *credentials(const char *auth) { return auth ? auth : "Basic YWRtaW46"; }

static char *skip_space(char *p) { return p + strspn(p, " \t\r\n"); }

static char *string_value(char *p, char *out, size_t size) {
    if (*p != '"')
        return NULL;
    p++;
    size_t used = 0;
    while (*p && *p != '"') {
        if (*p == '\\') {
            p++;
            if (!*p)
                return NULL;
            if (*p == 'u' && strspn(p + 1, "0123456789ABCDEFabcdef") >= 4) {
                unsigned c;
                sscanf(p + 1, "%4x", &c);
                p += 5;
                if (c >= 32 && c < 128 && used + 1 < size)
                    out[used++] = c;
                continue;
            }
        }
        if (used + 1 < size)
            out[used++] = *p;
        p++;
    }
    out[used] = 0;
    return *p ? p + 1 : NULL;
}

struct record {
    char ip[48], mac[18], name[80], band[32], signal[16], fastpath[8];
};

// RouterOS REST properties are flat string pairs. Retain only display fields.
static char *record(char *p, struct record *row) {
    if (!p)
        return NULL;
    p = strchr(p, '{');
    if (!p)
        return NULL;
    p = skip_space(p + 1);
    memset(row, 0, sizeof(*row));
    while (*p && *p != '}') {
        char key[64], discard[1], *dest = discard;
        size_t size = 1;
        p = string_value(p, key, sizeof(key));
        if (!p || *(p = skip_space(p)) != ':')
            return NULL;
        p = skip_space(p + 1);
#define FIELD(k, f)                                                                                \
    if (!strcmp(key, k)) {                                                                         \
        dest = row->f;                                                                             \
        size = sizeof(row->f);                                                                     \
    }
        FIELD("address", ip)
        FIELD("mac-address", mac)
        FIELD("host-name", name)
        FIELD("name", name)
        FIELD("band", band)
        FIELD("signal", signal)
        FIELD("ipv4-fast-path-active", fastpath)
#undef FIELD
        if (*p == '"')
            p = string_value(p, dest, size);
        else {
            size_t n = strcspn(p, ",} \t\r\n");
            if (n && n < size && (n != 4 || memcmp(p, "null", 4))) {
                memcpy(dest, p, n);
                dest[n] = 0;
            }
            p += n;
        }
        if (!p)
            return NULL;
        p = skip_space(p);
        if (*p == ',')
            p = skip_space(p + 1);
        else if (*p != '}')
            return NULL;
    }
    return *p ? p + 1 : NULL;
}

struct cache {
    counter expiry;
    char auth[1024];
};
static bool refresh(struct cache *cache, const char *auth) {
    if (!basic(auth))
        return true;
    if (now_ms() < cache->expiry && !strcmp(auth, cache->auth))
        return false;
    strcpy(cache->auth, auth);
    cache->expiry = now_ms() + 8000;
    return true;
}

// Keep conntrack directions distinct from hardware counters.
static void conntrack(FILE *out) {
    FILE *f = fopen(PROCFS "net/nf_conntrack", "r");
    if (!f)
        f = fopen(PROCFS "net/ip_conntrack", "r");
    if (!f)
        return;
    char line[2048];
    counter orig_packets = 0, orig_bytes = 0, reply_packets = 0, reply_bytes = 0;
    unsigned rows = 0;
    while (fgets(line, sizeof(line), f)) {
        char *orig = strstr(line, " packets=");
        char *reply = orig ? strstr(orig + 1, " packets=") : NULL;
        counter op, ob, rp, rb;
        if (!reply || sscanf(orig, " packets=%llu bytes=%llu", &op, &ob) != 2 ||
            sscanf(reply, " packets=%llu bytes=%llu", &rp, &rb) != 2)
            continue;
        orig_packets += op;
        orig_bytes += ob;
        reply_packets += rp;
        reply_bytes += rb;
        rows++;
    }
    fclose(f);
    if (rows)
        fprintf(out, ",\"conntrack\":{\"flows\":%u,\"orig_packets\":%llu,\"orig_bytes\":%llu,"
                     "\"reply_packets\":%llu,\"reply_bytes\":%llu}",
                rows, orig_packets, orig_bytes, reply_packets, reply_bytes);
}

void router_info(FILE *out, const char *auth) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    static struct cache cache;
    static struct record identity, settings;
    char buf[8192];
    auth = credentials(auth);
    pthread_mutex_lock(&lock);
    if (refresh(&cache, auth)) {
        memset(&identity, 0, sizeof(identity));
        memset(&settings, 0, sizeof(settings));
        record(rest("system/identity", auth, buf, sizeof(buf)), &identity);
        record(rest("ip/settings", auth, buf, sizeof(buf)), &settings);
    }
    fputs(",\"identity\":", out);
    quote(out, identity.name);
    fprintf(out, ",\"fastpath\":%s",
            !strcmp(settings.fastpath, "true")    ? "true"
            : !strcmp(settings.fastpath, "false") ? "false"
                                                  : "null");
    pthread_mutex_unlock(&lock);
    conntrack(out);
}

static struct record leases[128], stations[128], neighbors[256], arp[256];
static size_t nleases, nstations, nneighbors, narp;

static size_t query(const char *path, const char *auth, struct record *rows, size_t limit) {
    static char buf[65536];
    char *p = rest(path, auth, buf, sizeof(buf));
    size_t count = 0;
    while (count < limit && (p = record(p, &rows[count])))
        count++;
    return count;
}

// Called under the flow snapshot lock.
void refresh_clients(const char *auth) {
    static struct cache cache;
    auth = credentials(auth);
    if (!refresh(&cache, auth))
        return;
    nleases = query("ip/dhcp-server/lease", auth, leases, COUNT(leases));
    nstations = query("interface/wifi/registration-table", auth, stations, COUNT(stations));
    narp = query("ip/arp", auth, arp, COUNT(arp));
    nneighbors = query("ipv6/neighbor", auth, neighbors, COUNT(neighbors));
}

static bool parse_ip_addr(const char *ep, int *af, unsigned char out[16]) {
    if (!ep || !*ep)
        return false;
    if (strspn(ep, "0123456789ABCDEFabcdef") == 32 && (ep[32] == 0 || ep[32] == ':')) {
        for (int i = 0; i < 16; i++)
            sscanf(ep + 2 * i, "%2hhx", &out[i]);
        *af = AF_INET6;
        return true;
    }
    char buf[64];
    const char *start = ep;
    size_t len = strlen(ep);
    if (*start == '[') {
        const char *end = strchr(start + 1, ']');
        if (!end)
            return false;
        start++;
        len = (size_t)(end - start);
    } else {
        size_t colons = 0;
        const char *last = NULL;
        for (const char *p = start; *p; p++) {
            if (*p == ':') {
                colons++;
                last = p;
            }
        }
        if ((colons == 1 || colons == 8) && last)
            len = (size_t)(last - start);
    }
    if (!len || len >= sizeof(buf))
        return false;
    memcpy(buf, start, len);
    buf[len] = 0;
    if (inet_pton(AF_INET, buf, out) == 1) {
        *af = AF_INET;
        return true;
    }
    // RouterOS may qualify link-local neighbor addresses with a zone.
    char *zone = strchr(buf, '%');
    if (zone)
        *zone = 0;
    if (inet_pton(AF_INET6, buf, out) == 1) {
        *af = AF_INET6;
        return true;
    }
    return false;
}

static bool same_ip(const char *a, const char *b) {
    int af1, af2;
    unsigned char raw1[16], raw2[16];
    if (!parse_ip_addr(a, &af1, raw1) || !parse_ip_addr(b, &af2, raw2) || af1 != af2)
        return false;
    return !memcmp(raw1, raw2, af1 == AF_INET ? 4 : 16);
}

static bool lookup_client(const char *ep, const char *mac, const struct record **out_lease,
                          const char **out_mac) {
    const struct record *lease = NULL;
    const char *resolved = "";
    if (ep && *ep) {
        for (size_t i = 0; i < nleases; i++) {
            if (same_ip(ep, leases[i].ip)) {
                lease = &leases[i];
                resolved = lease->mac;
                break;
            }
        }
        if (!lease) {
            for (size_t i = 0; i < nneighbors; i++) {
                if (neighbors[i].mac[0] && same_ip(ep, neighbors[i].ip)) {
                    resolved = neighbors[i].mac;
                    break;
                }
            }
        }
    }
    if (!*resolved && mac && *mac) {
        for (size_t i = 0; i < nleases; i++)
            if (!strcasecmp(leases[i].mac, mac)) {
                lease = &leases[i];
                resolved = lease->mac;
                break;
            }
        if (!*resolved) {
            for (size_t i = 0; i < nstations; i++)
                if (!strcasecmp(stations[i].mac, mac)) {
                    resolved = stations[i].mac;
                    break;
                }
        }
        if (!*resolved) {
            for (size_t i = 0; i < nneighbors; i++)
                if (neighbors[i].mac[0] && !strcasecmp(neighbors[i].mac, mac)) {
                    resolved = neighbors[i].mac;
                    break;
                }
        }
    }
    if (!lease && *resolved) {
        for (size_t i = 0; i < nleases; i++)
            if (!strcasecmp(leases[i].mac, resolved)) {
                lease = &leases[i];
                break;
            }
    }
    *out_lease = lease;
    *out_mac = resolved;
    return lease != NULL || *resolved != 0;
}

static const char *address_by_mac(const struct record *rows, size_t count, const char *mac) {
    for (size_t i = 0; i < count; i++) {
        const char *ip = rows[i].ip;
        if (*ip && strcmp(ip, "0.0.0.0") && strcmp(ip, "::") && !strcasecmp(rows[i].mac, mac))
            return ip;
    }
    return NULL;
}

void bridge_endpoint(FILE *out, const char *side, const char *mac) {
    const char *ip = address_by_mac(arp, narp, mac);
    if (!ip)
        ip = address_by_mac(leases, nleases, mac);
    if (!ip)
        ip = address_by_mac(neighbors, nneighbors, mac);
    fprintf(out, ",\"%s_mac\":", side);
    quote(out, mac);
    fprintf(out, ",\"%s\":", side);
    quote(out, ip ? ip : mac);
    for (size_t i = 0; i < nleases; i++) {
        if (*leases[i].name && !strcasecmp(leases[i].mac, mac)) {
            fprintf(out, ",\"%s_hostname\":", side);
            quote(out, leases[i].name);
            break;
        }
    }
}

void client_info(FILE *out, const char *ep1, const char *mac1, const char *ep2) {
    const struct record *lease = NULL;
    const char *mac = "";
    if (!lookup_client(ep1, mac1, &lease, &mac)) {
        if (ep2 && *ep2)
            lookup_client(ep2, "", &lease, &mac);
        else if (mac1 && *mac1)
            mac = mac1;
    }
    if (lease) {
        fputs("\"hostname\":", out);
        quote(out, lease->name);
        fputs(",\"client_ip\":", out);
        quote(out, lease->ip);
        fputc(',', out);
    }
    for (size_t i = 0; i < nstations; i++) {
        if (*mac && !strcasecmp(mac, stations[i].mac)) {
            fputs("\"band\":", out);
            quote(out, stations[i].band);
            fputs(",\"rssi\":", out);
            quote(out, stations[i].signal);
            fputc(',', out);
            break;
        }
    }
    fputs("\"client_mac\":", out);
    quote(out, mac);
}
