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
        else
            p += strcspn(p, ",}");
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
}

static struct record leases[128], stations[128];
static size_t nleases, nstations;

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
}

void client_info(FILE *out, const char *endpoint, const char *mac) {
    size_t n = strcspn(endpoint, ":");
    for (size_t i = 0; i < nleases; i++) {
        struct record *r = &leases[i];
        if ((n && strlen(r->ip) == n && !strncmp(endpoint, r->ip, n)) ||
            (*mac && !strcasecmp(r->mac, mac))) {
            fputs("\"hostname\":", out);
            quote(out, r->name);
            fputs(",\"client_ip\":", out);
            quote(out, r->ip);
            mac = r->mac;
            fputc(',', out);
            break;
        }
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
