#include "webui.h"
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
    enum { ENABLE = 1, MINIMUM = 2, FLUSH = 3, WIFI = 4 };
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
            else if (consume(&p, "\"set_min_pkts\""))
                action = MINIMUM;
            else if (consume(&p, "\"flush\""))
                action = FLUSH;
            else
                return 400;
        } else if (!arg && consume(&p, "\"enabled\"") && consume(&p, ":")) {
            arg = ENABLE;
            if (consume(&p, "false"))
                value = 0;
            else if (!consume(&p, "true"))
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
        arg != (action == FLUSH ? 0 : action == WIFI ? ENABLE : action))
        return 400;
    const char *paths[] = {NULL, PPE "offload_enable", PPE "offload_min_pkts", PPE "flush",
                           PPE "wifi_offload_enable"};
    int fd = open(paths[action], O_WRONLY);
    if (fd < 0)
        return 503;
    char buf[16];
    int len = snprintf(buf, sizeof(buf), "%ld\n", value);
    bool ok = write(fd, buf, len) == len;
    close(fd);
    return ok ? 200 : 503;
}

static void headers(FILE *out, int code, const char *origin) {
    const char *reason = code == 200   ? "OK"
                         : code == 204 ? "No Content"
                         : code == 401 ? "Unauthorized"
                         : code == 403 ? "Forbidden"
                         : code == 404 ? "Not Found"
                         : code == 503 ? "Service Unavailable"
                                       : "Bad Request";
    fprintf(out,
            "HTTP/1.1 %d %s\r\nConnection: close\r\nContent-Type: "
            "application/json\r\nCache-Control: no-store\r\nVary: Origin\r\n",
            code, reason);
    if (origin)
        fprintf(out,
                "Access-Control-Allow-Origin: %s\r\nAccess-Control-Allow-Methods: GET, POST, "
                "OPTIONS\r\nAccess-Control-Allow-Headers: Authorization, Content-Type\r\n",
                origin);
    fputs("\r\n", out);
    if (code >= 400)
        fprintf(out, "{\"ok\":false,\"error\":\"%s\"}", code == 401 ? "auth_required" : reason);
}

static void request(FILE *io) {
    char buf[8192], *end = NULL;
    size_t used = 0;
    int fd = fileno(io);
    while (!end && used < sizeof(buf) - 1) {
        ssize_t n = recv(fd, buf + used, sizeof(buf) - 1 - used, 0);
        if (n <= 0 || memchr(buf + used, 0, n))
            return;
        used += n;
        buf[used] = 0;
        end = strstr(buf, "\r\n\r\n");
    }
    if (!end)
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
        else if (!strcasecmp(key, "Transfer-Encoding"))
            goto bad;
        if (field) {
            if (*field)
                goto bad;
            *field = line;
        }
    }
    if (!host || !same_host(host, origin)) {
        headers(io, 403, NULL);
        return;
    }
    if (!strncmp(route, "OPTIONS ", 8)) {
        headers(io, 204, origin);
        return;
    }
    if (!strcmp(route, "POST /api/control")) {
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
    int fd = socket(AF_INET, SOCK_STREAM, 0), one = 1;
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
        int client = accept(fd, NULL, NULL);
        pthread_t thread;
        if (client < 0 || pthread_create(&thread, NULL, serve, (void *)(intptr_t)client)) {
            if (client >= 0)
                close(client);
            sem_post(&slots);
        } else
            pthread_detach(thread);
    }
}
