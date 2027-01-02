#include "firmware.h"
#include "pon.h"
#include <sys/reboot.h>
#include <semaphore.h>
#include <signal.h>

static sem_t slots;
static pthread_mutex_t controls = PTHREAD_MUTEX_INITIALIZER;

static bool port_number(const char *s) {
    unsigned long port = strtoul(s, NULL, 10);
    return port && port <= 65535 && strspn(s, "0123456789") == strlen(s);
}

static size_t authority(const char *s) {
    size_t n = strspn(s, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_");
    if (*s == '[') {
        char addr[INET6_ADDRSTRLEN];
        struct in6_addr ip;
        n = strcspn(s, "]");
        if (s[n] != ']' || n > sizeof(addr) || n < 3)
            return 0;
        memcpy(addr, s + 1, n - 1);
        addr[n - 1] = 0;
        if (inet_pton(AF_INET6, addr, &ip) != 1)
            return 0;
        n++;
    }
    return !s[n] || (s[n] == ':' && port_number(s + n + 1)) ? n : 0;
}

static bool same_host(const char *host, const char *origin) {
    size_t n = authority(host);
    if (!n)
        return false;
    if (!origin)
        return true;
    if (!strncasecmp(origin, "http://", 7))
        origin += 7;
    else if (!strncasecmp(origin, "https://", 8))
        origin += 8;
    else
        return false;
    return authority(origin) == n && !strncasecmp(host, origin, n);
}

static bool consume(const char **p, const char *token) {
    *p += strspn(*p, " \r\n\t");
    size_t n = strlen(token);
    if (strncmp(*p, token, n))
        return false;
    *p += n;
    return true;
}

// Only accept one action and its exact typed argument, in either key order.
static int control(const char *p) {
    enum { ENABLE = 1, MINIMUM = 2, FLUSH = 3, WIFI, L2, WIFI_PEER };
    int action = 0, arg = 0;
    long value = 1;
    if (!consume(&p, "{"))
        return 400;
    do {
        if (!action && consume(&p, "\"action\"") && consume(&p, ":")) {
            if (consume(&p, "\"set_offload\""))
                action = ENABLE;
            else if (consume(&p, "\"set_wifi_offload\""))
                action = WIFI;
            else if (consume(&p, "\"set_l2_offload\""))
                action = L2;
            else if (consume(&p, "\"set_wifi_peer_offload\""))
                action = WIFI_PEER;
            else if (consume(&p, "\"set_min_pkts\""))
                action = MINIMUM;
            else if (consume(&p, "\"flush\""))
                action = FLUSH;
            else
                return 400;
        } else if (!arg && consume(&p, "\"enabled\"") && consume(&p, ":")) {
            arg = ENABLE;
            if (consume(&p, "false") || consume(&p, "0"))
                value = 0;
            else if (!consume(&p, "true") && !consume(&p, "1"))
                return 400;
        } else if (!arg && consume(&p, "\"value\"") && consume(&p, ":")) {
            arg = MINIMUM;
            p += strspn(p, " \r\n\t");
            if (*p < '1' || *p > '9')
                return 400;
            char *end;
            value = strtol(p, &end, 10);
            p = end;
            if (value < 1 || value > 1000)
                return 400;
        } else
            return 400;
    } while (consume(&p, ","));
    if (!consume(&p, "}") || p[strspn(p, " \r\n\t")] || !action ||
        arg != (action == FLUSH ? 0 : action == MINIMUM ? MINIMUM : ENABLE))
        return 400;
    bool use_zte = access(PPE "offload_enable", F_OK) != 0 &&
                   access(ZTE_CTL "offload_enable", F_OK) == 0;
    const char *paths[] = {NULL,
                           use_zte ? ZTE_CTL "offload_enable" : PPE "offload_enable",
                           PPE "offload_min_pkts",
                           use_zte ? ZTE_CTL "flush" : PPE "flush",
                           PPE "wifi_offload_enable",
                           l2_control(),
                           peer_control()};
    if (use_zte && action != ENABLE && action != FLUSH)
        return 503;
    int fd = open(paths[action], O_WRONLY);
    if (fd < 0)
        return 503;
    char buf[16];
    int len = snprintf(buf, sizeof(buf), "%ld\n", value);
    bool ok = write(fd, buf, len) == len;
    close(fd);
    return ok ? 200 : 503;
}

static const char *response_headers(FILE *out, int code, const char *origin) {
    const char *reason = code == 200   ? "OK"
                         : code == 204 ? "No Content"
                         : code == 401 ? "Unauthorized"
                         : code == 403 ? "Forbidden"
                         : code == 404 ? "Not Found"
                         : code == 409 ? "Conflict"
                         : code == 503 ? "Service Unavailable"
                                       : "Bad Request";
    fprintf(out,
            "HTTP/1.1 %d %s\r\nConnection: close\r\nContent-Type: "
            "application/json\r\nCache-Control: no-store\r\nVary: Origin\r\n",
            code, reason);
    if (origin)
        fprintf(out,
                "Access-Control-Allow-Origin: %s\r\nAccess-Control-Allow-Methods: GET, POST, DELETE, "
                "OPTIONS\r\nAccess-Control-Allow-Headers: Authorization, Content-Type\r\n",
                origin);
    fputs("\r\n", out);
    return reason;
}

static void headers(FILE *out, int code, const char *origin) {
    const char *reason = response_headers(out, code, origin);
    if (code >= 400)
        fprintf(out, "{\"ok\":false,\"error\":\"%s\"}", code == 401 ? "auth_required" : reason);
}

static pthread_mutex_t firmware_mutex = PTHREAD_MUTEX_INITIALIZER;

static void *reboot_later(void *ptr) {
    int lock = (intptr_t)ptr;
    usleep(1500000);
    sync();
    reboot(RB_AUTOBOOT);
    close(lock);
    return NULL;
}
static const char *upload(int fd, const char *body, size_t have, size_t len) {
    struct timeval timeout = {.tv_sec = 60};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)))
        return "Cannot set upload timeout";
    const char *tmp = FW_STAGE ".tmp";
    if (unlink(tmp) && errno != ENOENT)
        return "Cannot clear temporary upload";
    int file = open(tmp, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (file < 0)
        return "Cannot create temporary upload";
    char buf[16384];
    const char *error = NULL;
    while (len) {
        if (!have) {
            ssize_t n = recv(fd, buf, len < sizeof(buf) ? len : sizeof(buf), 0);
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0) {
                error = "Incomplete upload";
                break;
            }
            body = buf;
            have = n;
        }
        ssize_t written = write(file, body, have);
        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0) {
            error = "Cannot write upload to RAM";
            break;
        }
        body += written;
        have -= written;
        len -= written;
    }
    if (close(file) && !error)
        error = "Cannot finish temporary upload";
    if (!error && rename(tmp, FW_STAGE))
        error = "Cannot stage upload";
    if (error)
        unlink(tmp);
    return error;
}
// A body can still be in flight when origin validation, auth or the upgrade lock
// rejects a request. Send FIN before closing, then drain for a bounded time
// so unread data cannot turn the HTTP error into a TCP reset.
static void reject_request(FILE *io, int code, const char *origin) {
    headers(io, code, origin);
    fflush(io);
    int fd = fileno(io);
    shutdown(fd, SHUT_WR);
    struct timeval timeout = {.tv_usec = 100000};
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)))
        return;
    char discard[4096];
    counter deadline = now_ms() + 150;
    while (now_ms() < deadline && recv(fd, discard, sizeof(discard), 0) > 0)
        continue;
}

static void firmware_post(FILE *io, const char *route, const char *origin, const char *body,
                          size_t have, size_t len, bool expect) {
    bool stage = !strcmp(route, "stage");
    bool upgrade = !strcmp(route, "upgrade") || !strcmp(route, "upgrade?keep_config=0") ||
                   !strcmp(route, "upgrade?keep_config=1");
    bool clear = !strcmp(route, "clear");
    bool flash = !strcmp(route, "flash");
    bool reset = !strcmp(route, "factory-reset");
    bool syncing = !strcmp(route, "sync");
    if (!stage && !upgrade && !flash && !reset && !syncing && !clear) {
        reject_request(io, 404, origin);
        return;
    }
    if (fw_read_only()) {
        reject_request(io, 403, origin);
        return;
    }
    if (have > len || ((stage || upgrade) ? (!len || len > 64 * 1024 * 1024)
                       : flash || clear   ? (!len || len > 512)
                                          : len != 0)) {
        reject_request(io, 400, origin);
        return;
    }
    if (pthread_mutex_trylock(&firmware_mutex)) {
        reject_request(io, 409, origin);
        return;
    }
    int lock = fw_lock();
    if (lock < 0) {
        reject_request(io, errno == EAGAIN ? 409 : 503, origin);
        pthread_mutex_unlock(&firmware_mutex);
        return;
    }
    int fd = fileno(io);
    if (expect && !have && len) {
        fputs("HTTP/1.1 100 Continue\r\n\r\n", io);
        fflush(io);
    }
    struct fw_info info;
    const char *error = NULL;
    char sha[65];
    bool keep = strcmp(route, "upgrade?keep_config=0") != 0;
    if (stage || upgrade) {
        error = upload(fd, body, have, len);
        if (!error && !fw_inspect(FW_STAGE, NULL, &info)) {
            error = info.error;
            unlink(FW_STAGE);
        }
        if (!error)
            strcpy(sha, info.sha256);
    } else if (flash || clear) {
        char json[513];
        memcpy(json, body, have);
        while (have < len) {
            ssize_t n = recv(fd, json + have, len - have, 0);
            if (n <= 0)
                break;
            have += n;
        }
        json[have] = 0;
        if (have != len || memchr(json, 0, len) || !fw_options(json, sha, clear ? NULL : &keep))
            error = "Invalid firmware options";
        else if (clear && (!fw_inspect(FW_STAGE, NULL, &info) || strcasecmp(info.sha256, sha) ||
                           unlink(FW_STAGE)))
            error = "Cannot clear image or staged image changed";
    } else if (syncing)
        error = fw_sync();
    else
        error = fw_reset();
    if (!error && (flash || upgrade))
        error = fw_flash(FW_STAGE, sha, keep);
    if (error) {
        response_headers(io, 400, origin);
        fputs("{\"ok\":false,\"error\":", io);
        quote(io, error);
        fputc('}', io);
    } else {
        headers(io, 200, origin);
        if (stage)
            fw_json(io, &info);
        else if (clear)
            fputs("{\"ok\":true}", io);
        else if (syncing)
            fw_status(io);
        else {
            fputs("{\"ok\":true,\"rebooting\":true", io);
            if (!reset)
                fprintf(io, ",\"sha256\":\"%s\"", sha);
            fputc('}', io);
            fflush(io);
            shutdown(fd, SHUT_WR);
            pthread_t thread;
            if (!pthread_create(&thread, NULL, reboot_later, (void *)(intptr_t)lock))
                pthread_detach(thread);
            else
                reboot_later((void *)(intptr_t)lock);
            lock = -1;
        }
    }
    if (lock >= 0)
        close(lock);
    pthread_mutex_unlock(&firmware_mutex);
}

// RouterOS serves these files in production. The VM can exercise the same
// assets directly, without installing a web server or exposing other paths.
static bool simulation_asset(FILE *io, const char *route) {
    const char *dir = getenv("PON_SIM_ASSETS");
    if (!dir || !getenv("PON_SIM") || strcmp(getenv("PON_SIM"), "1") ||
        strncmp(route, "GET /webfig/", 12))
        return false;
    const char *files[] = {"pon.html", "npu.html", "firmware.html", "npu-cockpit.css", "npu-cockpit.js"};
    for (size_t i = 0; i < COUNT(files); i++) {
        if (strcmp(route + 12, files[i]))
            continue;
        char path[4096], buf[4096];
        if (snprintf(path, sizeof(path), "%s/%s", dir, files[i]) >= (int)sizeof(path))
            return false;
        FILE *file = fopen(path, "re");
        if (!file)
            return false;
        fprintf(io, "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: text/%s; charset=utf-8\r\n\r\n",
                i == 4 ? "javascript" : i == 3 ? "css" : "html");
        size_t n;
        while ((n = fread(buf, 1, sizeof(buf), file)))
            fwrite(buf, 1, n, io);
        fclose(file);
        return true;
    }
    return false;
}

static void request(FILE *io) {
    char buf[8192], *end = NULL;
    size_t used = 0;
    int fd = fileno(io);
    while (!end && used < sizeof(buf) - 1) {
        ssize_t n = recv(fd, buf + used, sizeof(buf) - 1 - used, 0);
        if (n <= 0)
            return;
        used += n;
        buf[used] = 0;
        end = memmem(buf, used, "\r\n\r\n", 4);
    }
    if (!end || memchr(buf, 0, end - buf))
        goto bad;
    *end = 0;
    char *body = end + 4, *cursor = buf, *route = strsep(&cursor, "\r");
    if (!cursor)
        goto bad;
    char *version = strstr(route, " HTTP/1.");
    if (!version || strcmp(version, " HTTP/1.1"))
        goto bad;
    *version = 0;
    const char *host = NULL, *origin = NULL, *auth = NULL, *length = NULL;
    bool expect = false;
    while (cursor) {
        if (*cursor++ != '\n')
            goto bad;
        char *line = strsep(&cursor, "\r");
        if (strchr(line, '\n'))
            goto bad;
        char *key = strsep(&line, ":");
        if (!line)
            goto bad;
        line += strspn(line, " \t");
        const char **field = NULL;
        if (!strcasecmp(key, "Host"))
            field = &host;
        else if (!strcasecmp(key, "Origin"))
            field = &origin;
        else if (!strcasecmp(key, "Authorization"))
            field = &auth;
        else if (!strcasecmp(key, "Content-Length"))
            field = &length;
        else if (!strcasecmp(key, "Expect"))
            expect = !strcasecmp(line, "100-continue");
        else if (!strcasecmp(key, "Transfer-Encoding"))
            goto bad;
        if (field) {
            if (*field)
                goto bad;
            *field = line;
        }
    }
    if (!host || !same_host(host, origin)) {
        reject_request(io, 403, NULL);
        return;
    }
    if (!strncmp(route, "OPTIONS ", 8)) {
        headers(io, 204, origin);
        return;
    }
    if (simulation_asset(io, route))
        return;
    const char *path = strchr(route, ' ');
    if (path && !strncmp(path, " /api/pon/", 10)) {
        if (length && (!*length || length[strspn(length, "0123456789")]))
            goto bad;
        size_t len = length ? strtoul(length, NULL, 10) : 0;
        size_t have = used - (body - buf);
        if (len > 16384 || have > len || expect)
            goto bad;
        char payload[16385];
        memcpy(payload, body, have);
        while (have < len) {
            ssize_t n = recv(fd, payload + have, len - have, 0);
            if (n <= 0) goto bad;
            have += n;
        }
        if (memchr(payload, 0, len)) goto bad;
        payload[len] = 0;
        char *reply = NULL;
        int code = pon_request(route, auth, payload, &reply);
        if (reply) {
            response_headers(io, code, origin);
            fputs(reply, io);
            free(reply);
        } else {
            headers(io, code, origin);
        }
        return;
    }
    const char prefix[] = "POST /api/firmware/";
    if (!strcmp(route, "GET /api/firmware") || !strcmp(route, "GET /api/firmware/status")) {
        headers(io, 200, origin);
        fw_status(io);
    } else if (!strncmp(route, prefix, sizeof(prefix) - 1)) {
        if (!authorize(auth)) {
            reject_request(io, 401, origin);
            return;
        }
        if (length && (!*length || length[strspn(length, "0123456789")]))
            goto bad;
        firmware_post(io, route + sizeof(prefix) - 1, origin, body, used - (body - buf),
                      length ? strtoul(length, NULL, 10) : 0, expect);
    } else if (!strcmp(route, "POST /api/control")) {
        if (!authorize(auth)) {
            headers(io, 401, origin);
            return;
        }
        if (!length || strspn(length, "0123456789") != strlen(length))
            goto bad;
        size_t len = strtoul(length, NULL, 10);
        if (!len || len > 512 || len >= sizeof(buf) - (size_t)(body - buf))
            goto bad;
        size_t have = used - (body - buf);
        while (have < len) {
            ssize_t n = recv(fd, body + have, len - have, 0);
            if (n <= 0)
                return;
            have += n;
        }
        if (have != len || memchr(body, 0, len))
            goto bad;
        body[len] = 0;
        pthread_mutex_lock(&controls);
        int code = control(body);
        headers(io, code, origin);
        if (code == 200)
            settings(io);
        pthread_mutex_unlock(&controls);
    } else if (!strcmp(route, "GET /api/status")) {
        headers(io, 200, origin);
        status(io, auth);
    } else if (!strcmp(route, "GET /api/telemetry")) {
        headers(io, 200, origin);
        telemetry(io);
    } else if (!strcmp(route, "GET /api/flows")) {
        headers(io, 200, origin);
        flows(io, auth);
    } else
        headers(io, 404, origin);
    return;
bad:
    headers(io, 400, NULL);
}

static void *serve(void *ptr) {
    int fd = (intptr_t)ptr;
    struct timeval timeout = {.tv_sec = 3};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
    FILE *io = fdopen(fd, "w");
    if (io) {
        request(io);
        fclose(io);
    } else
        close(fd);
    sem_post(&slots);
    return NULL;
}

int main(int argc, char **argv) {
    int port = 8088;
    if (argc == 3 && !strcmp(argv[1], "-p") && port_number(argv[2]))
        port = atoi(argv[2]);
    else if (argc != 1)
        return 2;
    signal(SIGPIPE, SIG_IGN);
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0), one = 1;
    struct sockaddr_in addr = {
        .sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = INADDR_ANY};
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    if (bind(fd, (void *)&addr, sizeof(addr)) || listen(fd, 16)) {
        perror("listen");
        return 1;
    }
    init_hardware();
    sem_init(&slots, 0, 5);
    for (;;) {
        if (sem_wait(&slots))
            continue;
        int client = accept4(fd, NULL, NULL, SOCK_CLOEXEC);
        pthread_t thread;
        if (client < 0 || pthread_create(&thread, NULL, serve, (void *)(intptr_t)client)) {
            if (client >= 0)
                close(client);
            sem_post(&slots);
        } else
            pthread_detach(thread);
    }
}
