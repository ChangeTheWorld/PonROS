#include "pon.h"
#include "cJSON.h"
#include "webui.h"
#include <glob.h>
#include <limits.h>
#include <math.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define BASE "/flash/onutik/pon/"
#define get cJSON_GetObjectItemCaseSensitive
#define obj cJSON_AddObjectToObject
#define str cJSON_AddStringToObject
#define num cJSON_AddNumberToObject
#define flag cJSON_AddBoolToObject
typedef cJSON Json;

static const char *env(const char *key, const char *fallback) {
    const char *v = getenv(key);
    return v && *v ? v : fallback;
}
static bool sim(void) { return !strcmp(env("PON_SIM", "0"), "1"); }
static bool zte_backend(void) {
    const char *forced = getenv("PON_BACKEND");
    return (forced && !strcmp(forced, "zte")) || access(BASE "zte-ponctl", X_OK) == 0 ||
           access(SYSFS "kernel/debug/zx279133_pon/status", R_OK) == 0;
}
static const char *conf_path(void) { return env("PON_CONF_PATH", "/flash/rw/pon.conf"); }
static const char *zte_base(void) { return env("PON_ZTE_BASE", BASE); }
static const char *vlan_path(void) { return env("PON_SIM_VLANS_PATH", "/tmp/pon-sim-vlans.json"); }
static const char *value(Json *j, const char *key) {
    const char *s = cJSON_GetStringValue(get(j, key));
    return s ? s : "";
}
static void copy(Json *to, const char *key, Json *item) {
    cJSON_AddItemToObject(to, key, item ? cJSON_Duplicate(item, 1) : cJSON_CreateNull());
}
static bool authorized(const char *auth) {
    const char *cred = getenv("PON_SIM_AUTH");
    if (!sim() || !cred)
        return authorize(auth);
    if (!auth || strncasecmp(auth, "Basic ", 6))
        return false;
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    unsigned bits = 0, n = 0;
    auth += 6;
    for (const unsigned char *p = (const unsigned char *)cred; *p; p++) {
        bits = (bits << 8) | *p;
        n += 8;
        while (n >= 6) {
            n -= 6;
            if (*auth++ != alphabet[(bits >> n) & 63])
                return false;
        }
    }
    if (n && *auth++ != alphabet[(bits << (6 - n)) & 63])
        return false;
    return !strcmp(auth, n == 2 ? "==" : n == 4 ? "=" : "");
}

static bool atomic_save(const char *path, const char *data) {
    char tmp[4096];
    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    if (snprintf(tmp, sizeof(tmp), "%.*s.onutik-tmp-%s", (int)(name - path), path, name) >=
        (int)sizeof(tmp))
        return false;
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    size_t len = strlen(data);
    bool ok = write(fd, data, len) == (ssize_t)len && !fsync(fd);
    if (close(fd) || !ok || rename(tmp, path)) {
        unlink(tmp);
        return false;
    }
    return true;
}
static void persist(void) {
    FILE *f = fopen("/ram/onutik-persist-d.pid", "re");
    int pid;
    if (!f)
        return;
    if (fscanf(f, "%d", &pid) == 1 && pid > 1) {
        char path[64];
        struct stat proc, exe;
        snprintf(path, sizeof(path), "/proc/%d/exe", pid);
        if (!stat(path, &proc) && !stat("/flash/onutik/bin/onutik-persist-d", &exe) &&
            proc.st_dev == exe.st_dev && proc.st_ino == exe.st_ino)
            kill(pid, SIGUSR1);
    }
    fclose(f);
}
static bool clean(const char *s) {
    if (strlen(s) > 128)
        return false;
    for (; *s; s++)
        if (*s < 32 || *s > 126 || strchr("'\"\\", *s))
            return false;
    return true;
}
static bool hex(const char *s, size_t n) {
    return strlen(s) == n && strspn(s, "0123456789abcdefABCDEF") == n;
}
static bool integer(const char *s, unsigned long min, unsigned long max) {
    if (!*s || s[strspn(s, "0123456789")])
        return false;
    errno = 0;
    unsigned long v = strtoul(s, NULL, 10);
    return !errno && v >= min && v <= max;
}
static bool valid(Json *config) {
    if (zte_backend()) {
        Json *x = get(config, "xpon"), *m = get(config, "omci"), *o = get(config, "oam");
        const char *mode = value(x, "mode"), *sn = value(x, "serial_number"),
                   *reg = value(x, "registration_id"), *vendor = value(m, "vendor_id"),
                   *mac = value(x, "pon_mac");
        if (!*vendor)
            vendor = value(x, "vendor_id");
        const char *modes[] = {"", "disabled", "gpon", "xgpon", "xgspon", "epon",
                               "10gepon", "10gepon_sym", "epon-10g-1g", "epon-10g-10g"};
        bool mode_ok = false;
        for (size_t i = 0; i < COUNT(modes); i++)
            mode_ok |= !strcmp(mode, modes[i]);
        bool sn_ok = !*sn || hex(sn, 16) ||
                     (strlen(sn) == 12 && strspn(sn, " !#$%&()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~") >= 4 &&
                      hex(sn + 4, 8));
        bool reg_ok = !*reg || (strlen(reg) <= 36 && strncmp(reg, "hex:", 4) &&
                                strncmp(reg, "text:", 5)) ||
                      (!strncmp(reg, "text:", 5) && strlen(reg + 5) <= 36 && reg[5]) ||
                      (!strncmp(reg, "hex:", 4) && hex(reg + 4, strlen(reg + 4)) &&
                       strlen(reg + 4) <= 72 && reg[4]);
        bool vendor_ok = !*vendor || (strlen(vendor) == 4 && clean(vendor));
        bool mac_ok = !*mac || (strlen(mac) == 17 && mac[2] == ':' && mac[5] == ':' &&
                                mac[8] == ':' && mac[11] == ':' && mac[14] == ':' &&
                                hex((char[]){mac[0], mac[1], 0}, 2) &&
                                hex((char[]){mac[3], mac[4], 0}, 2) &&
                                hex((char[]){mac[6], mac[7], 0}, 2) &&
                                hex((char[]){mac[9], mac[10], 0}, 2) &&
                                hex((char[]){mac[12], mac[13], 0}, 2) &&
                                hex((char[]){mac[15], mac[16], 0}, 2));
        const char *ver = value(m, "omcc_version"), *disable = value(m, "disable_enhanced_security");
        bool ver_ok = !*ver || (!strncmp(ver, "0x", 2) && hex(ver + 2, 2) &&
                                strtol(ver, NULL, 16) >= 128 && strtol(ver, NULL, 16) <= 180);
        bool dis_ok = !*disable || !strcmp(disable, "0") || !strcmp(disable, "1");
        const char *op = value(o, "operator"), *oui = value(o, "ctc_oui"), *gp = value(o, "ge_ports");
        bool oam_ok = (!*op || !strcmp(op, "ctc") || !strcmp(op, "ieee")) &&
                      (!*oui || hex(oui, 6)) && (!*gp || integer(gp, 1, 16));
        return mode_ok && sn_ok && reg_ok && vendor_ok && mac_ok && ver_ok && dis_ok && oam_ok &&
               strlen(value(m, "loid")) <= 128 && strlen(value(m, "loid_password")) <= 128 &&
               strlen(value(x, "loid")) <= 128 && strlen(value(x, "loid_password")) <= 128;
    }
    Json *x = get(config, "xpon"), *m = get(config, "omci"), *o = get(config, "oam");
    const char *mode = value(x, "mode"), *sn = value(x, "serial_number"),
               *reg = value(x, "registration_id");
    if (strcmp(value(x, "device"), "pon1") || strcmp(value(m, "device"), "omci0") ||
        strcmp(value(o, "device"), "oam0") || strcmp(value(m, "line"), "line0") ||
        strcmp(value(o, "line"), "line0"))
        return false;
    if (*mode && strcmp(mode, "xgpon") && strcmp(mode, "xgspon") && strcmp(mode, "epon-10g-1g") &&
        strcmp(mode, "epon-10g-10g"))
        return false;
    if (*sn && !hex(sn, 16) &&
        !(strspn(sn, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789") >= 4 && hex(sn + 4, 8)))
        return false;
    if (*reg && !(!strncmp(reg, "text:", 5) && reg[5] && strlen(reg + 5) <= 36) &&
        !(!strncmp(reg, "hex:", 4) && reg[4] && strlen(reg + 4) <= 72 &&
          hex(reg + 4, strlen(reg + 4))))
        return false;
    const char *ver = value(m, "omcc_version"), *disable = value(m, "disable_enhanced_security");
    if (strncmp(ver, "0x", 2) || !hex(ver + 2, 2) || strtol(ver, NULL, 16) < 128 ||
        strtol(ver, NULL, 16) > 180 || (strcmp(disable, "0") && strcmp(disable, "1")) ||
        !integer(value(m, "alloc_id_timeout"), 0, UINT32_MAX))
        return false;
    const char *chip = value(o, "chipset_id"), *op = value(o, "operator");
    if (!hex(value(o, "ctc_oui"), 6) || (*chip && !hex(chip, 16)) ||
        (strcmp(op, "ctc") && strcmp(op, "ieee")) || !integer(value(o, "ge_ports"), 1, 16))
        return false;
    char versions[129], *p = versions, *part;
    snprintf(versions, sizeof(versions), "%s", value(o, "ctc_versions"));
    bool any = false;
    while ((part = strsep(&p, " ,"))) {
        if (!*part)
            continue;
        if (!strncmp(part, "0x", 2))
            part += 2;
        if (!hex(part, 1) && !hex(part, 2))
            return false;
        any = true;
    }
    return any || !*value(o, "ctc_versions");
}
static Json *config_load(void) {
    Json *cfg = cJSON_CreateObject(), *section = NULL;
    Json *x = obj(cfg, "xpon"), *m = obj(cfg, "omci"), *o = obj(cfg, "oam");
    str(x, "device", "pon1");
    str(x, "mode", "");
    str(x, "serial_number", "");
    str(x, "registration_id", "");
    str(x, "enabled", "0");
    str(x, "pon_mac", "");
    str(x, "netdev", "pon1");
    str(x, "vendor_id", "");
    str(x, "loid", "");
    str(x, "loid_password", "");
    const char *shared[] = {"vendor_id",        "equipment_id", "hardware_version",
                            "software_version", "loid",         "loid_password"};
    for (size_t i = 0; i < COUNT(shared); i++) {
        str(m, shared[i], "");
        str(o, shared[i], "");
    }
    str(m, "line", "line0");
    str(m, "device", "omci0");
    str(m, "omcc_version", "0xb0");
    str(m, "disable_enhanced_security", "0");
    str(m, "alloc_id_timeout", "30");
    str(m, "operator_id", "");
    str(o, "line", "line0");
    str(o, "device", "oam0");
    str(o, "operator", "ctc");
    str(o, "ctc_oui", "111111");
    str(o, "ctc_versions", "21 30");
    str(o, "model", "");
    str(o, "firmware_version", "");
    str(o, "chipset_id", "");
    str(o, "ge_ports", "1");
    if (zte_backend()) {
        FILE *zf = fopen(conf_path(), "re");
        char line[512], key[64], val[256];
        while (zf && fgets(line, sizeof(line), zf)) {
            if (sscanf(line, " option %63s %255[^\r\n]", key, val) != 2)
                continue;
            char *v = val;
            v += strspn(v, " \t");
            if (*v == '\'' || *v == '"') {
                v++;
                char delimiter = v[-1];
                char *end = strrchr(v, delimiter);
                if (end) *end = 0;
            }
            if (!strcmp(key, "enabled")) cJSON_SetValuestring(get(x, "enabled"), v);
            else if (!strcmp(key, "mode")) {
                if (!strcmp(v, "disabled")) v = "";
                else if (!strcmp(v, "10gepon")) v = "epon-10g-1g";
                else if (!strcmp(v, "10gepon_sym")) v = "epon-10g-10g";
                cJSON_SetValuestring(get(x, "mode"), v);
            }
            else if (!strcmp(key, "serial_number") || !strcmp(key, "sn")) cJSON_SetValuestring(get(x, "serial_number"), v);
            else if (!strcmp(key, "registration_id") || !strcmp(key, "reg_id") || !strcmp(key, "regid")) cJSON_SetValuestring(get(x, "registration_id"), v);
            else if (!strcmp(key, "vendor_id")) { cJSON_SetValuestring(get(x, "vendor_id"), v); cJSON_SetValuestring(get(m, "vendor_id"), v); cJSON_SetValuestring(get(o, "vendor_id"), v); }
            else if (!strcmp(key, "loid")) { cJSON_SetValuestring(get(x, "loid"), v); cJSON_SetValuestring(get(m, "loid"), v); cJSON_SetValuestring(get(o, "loid"), v); }
            else if (!strcmp(key, "loid_password")) { cJSON_SetValuestring(get(x, "loid_password"), v); cJSON_SetValuestring(get(m, "loid_password"), v); cJSON_SetValuestring(get(o, "loid_password"), v); }
            else if (!strcmp(key, "equipment_id")) { cJSON_SetValuestring(get(m, "equipment_id"), v); cJSON_SetValuestring(get(o, "equipment_id"), v); }
            else if (!strcmp(key, "hardware_version")) { cJSON_SetValuestring(get(m, "hardware_version"), v); cJSON_SetValuestring(get(o, "hardware_version"), v); }
            else if (!strcmp(key, "software_version")) { cJSON_SetValuestring(get(m, "software_version"), v); cJSON_SetValuestring(get(o, "software_version"), v); }
            else if (!strcmp(key, "operator_id")) cJSON_SetValuestring(get(m, "operator_id"), v);
            else if (!strcmp(key, "omcc_version")) cJSON_SetValuestring(get(m, "omcc_version"), v);
            else if (!strcmp(key, "disable_enhanced_security")) cJSON_SetValuestring(get(m, "disable_enhanced_security"), v);
            else if (!strcmp(key, "alloc_id_timeout")) cJSON_SetValuestring(get(m, "alloc_id_timeout"), v);
            else if (!strcmp(key, "oam_operator") || !strcmp(key, "operator")) cJSON_SetValuestring(get(o, "operator"), v);
            else if (!strcmp(key, "ctc_oui")) cJSON_SetValuestring(get(o, "ctc_oui"), v);
            else if (!strcmp(key, "ctc_versions")) cJSON_SetValuestring(get(o, "ctc_versions"), v);
            else if (!strcmp(key, "model") || !strcmp(key, "onu_model")) cJSON_SetValuestring(get(o, "model"), v);
            else if (!strcmp(key, "firmware_version")) cJSON_SetValuestring(get(o, "firmware_version"), v);
            else if (!strcmp(key, "chipset_id")) cJSON_SetValuestring(get(o, "chipset_id"), v);
            else if (!strcmp(key, "ge_ports")) cJSON_SetValuestring(get(o, "ge_ports"), v);
            else if (!strcmp(key, "pon_mac")) cJSON_SetValuestring(get(x, "pon_mac"), v);
            else if (!strcmp(key, "netdev") || !strcmp(key, "device")) cJSON_SetValuestring(get(x, "netdev"), v);
        }
        if (zf) fclose(zf);
        return cfg;
    }
    FILE *f = fopen(conf_path(), "re");
    if (!f) {
        if (errno == ENOENT)
            return cfg;
        cJSON_Delete(cfg);
        return NULL;
    }
    char line[512], key[64];
    bool ok = true;
    while (fgets(line, sizeof(line), f)) {
        char *p = line + strspn(line, " \t");
        if (!*p || *p == '#' || *p == '\n' || *p == '\r')
            continue;
        if (sscanf(p, "config %63s", key) == 1) {
            section = get(cfg, key);
            if (!section)
                ok = false;
            continue;
        }
        int offset = 0;
        if (sscanf(p, "option %63s %n", key, &offset) != 1 || !offset || !get(section, key)) {
            ok = false;
            break;
        }
        p += offset;
        char delim = *p == '\'' || *p == '"' ? *p++ : 0;
        char *end = delim ? strchr(p, delim) : p + strcspn(p, " \t\r\n");
        if (!end || end - p > 128) {
            ok = false;
            break;
        }
        *end = 0;
        if (!clean(p)) {
            ok = false;
            break;
        }
        cJSON_SetValuestring(get(section, key), p);
    }
    if (ferror(f))
        ok = false;
    fclose(f);
    if (ok)
        return cfg;
    cJSON_Delete(cfg);
    return NULL;
}
static bool merge(Json *cfg, Json *body) {
    Json *s, *item;
    if (!body->child)
        return false;
    cJSON_ArrayForEach(s, body) {
        Json *section = get(cfg, s->string);
        if (!section || !cJSON_IsObject(s) || get(body, s->string) != s)
            return false;
        cJSON_ArrayForEach(item, s) {
            Json *dest = get(section, item->string);
            if (!dest || get(s, item->string) != item)
                return false;
            char buf[32];
            const char *v = cJSON_GetStringValue(item);
            if (cJSON_IsBool(item) && !strcmp(item->string, "disable_enhanced_security"))
                v = cJSON_IsTrue(item) ? "1" : "0";
            if (cJSON_IsNumber(item) && item->valuedouble == item->valueint) {
                snprintf(buf, sizeof(buf), "%d", item->valueint);
                v = buf;
            }
            if (!v || !clean(v) || !cJSON_SetValuestring(dest, v))
                return false;
            if (zte_backend() &&
                (!strcmp(item->string, "vendor_id") || !strcmp(item->string, "loid") ||
                 !strcmp(item->string, "loid_password") || !strcmp(item->string, "equipment_id") ||
                 !strcmp(item->string, "hardware_version") ||
                 !strcmp(item->string, "software_version"))) {
                Json *mx = get(cfg, "xpon"), *mm = get(cfg, "omci"), *mo = get(cfg, "oam");
                const char *mode = value(mx, "mode");
                bool is_ep = !strncmp(mode, "epon", 4) || !strncmp(mode, "10gepon", 7);
                bool primary = (!strcmp(s->string, "xpon")) ||
                               (!is_ep && !strcmp(s->string, "omci")) ||
                               (is_ep && !strcmp(s->string, "oam"));
                if (primary) {
                    if (get(mx, item->string))
                        cJSON_SetValuestring(get(mx, item->string), v);
                    if (get(mm, item->string))
                        cJSON_SetValuestring(get(mm, item->string), v);
                    if (get(mo, item->string))
                        cJSON_SetValuestring(get(mo, item->string), v);
                }
            }
        }
    }
    return valid(cfg);
}
static bool save_config(Json *cfg) {
    if (zte_backend()) {
        Json *x = get(cfg, "xpon"), *m = get(cfg, "omci"), *o = get(cfg, "oam");
        const char *mode = value(x, "mode");
        bool is_ep = !strncmp(mode, "epon", 4) || !strncmp(mode, "10gepon", 7);
        Json *proto = is_ep ? o : m;
        cJSON_SetValuestring(get(x, "enabled"), (*mode && strcmp(mode, "disabled")) ? "1" : "0");
        const char *vendor = value(proto, "vendor_id");
        if (!*vendor)
            vendor = value(x, "vendor_id");
        const char *loid = value(proto, "loid");
        if (!*loid)
            loid = value(x, "loid");
        const char *loid_pw = value(proto, "loid_password");
        if (!*loid_pw)
            loid_pw = value(x, "loid_password");
        char *buf = NULL;
        size_t len = 0;
        FILE *out = open_memstream(&buf, &len);
        if (!out)
            return false;
        fprintf(out, "config pon 'main'\n");
        fprintf(out, "\toption enabled '%s'\n", value(x, "enabled"));
        fprintf(out, "\toption mode '%s'\n", mode);
        fprintf(out, "\toption serial_number '%s'\n", value(x, "serial_number"));
        fprintf(out, "\toption registration_id '%s'\n", value(x, "registration_id"));
        fprintf(out, "\toption loid '%s'\n", loid);
        fprintf(out, "\toption loid_password '%s'\n", loid_pw);
        fprintf(out, "\toption vendor_id '%s'\n", vendor);
        fprintf(out, "\toption equipment_id '%s'\n", value(proto, "equipment_id"));
        fprintf(out, "\toption hardware_version '%s'\n", value(proto, "hardware_version"));
        fprintf(out, "\toption software_version '%s'\n", value(proto, "software_version"));
        fprintf(out, "\toption operator_id '%s'\n", value(m, "operator_id"));
        fprintf(out, "\toption omcc_version '%s'\n", value(m, "omcc_version"));
        fprintf(out, "\toption disable_enhanced_security '%s'\n", value(m, "disable_enhanced_security"));
        fprintf(out, "\toption alloc_id_timeout '%s'\n", value(m, "alloc_id_timeout"));
        fprintf(out, "\toption oam_operator '%s'\n", value(o, "operator"));
        fprintf(out, "\toption ctc_oui '%s'\n", value(o, "ctc_oui"));
        fprintf(out, "\toption ctc_versions '%s'\n", value(o, "ctc_versions"));
        fprintf(out, "\toption onu_model '%s'\n", value(o, "model"));
        fprintf(out, "\toption firmware_version '%s'\n", value(o, "firmware_version"));
        fprintf(out, "\toption chipset_id '%s'\n", value(o, "chipset_id"));
        fprintf(out, "\toption ge_ports '%s'\n", value(o, "ge_ports"));
        fprintf(out, "\toption pon_mac '%s'\n", value(x, "pon_mac"));
        fprintf(out, "\toption netdev '%s'\n", value(x, "netdev"));
        bool ok = !fclose(out) && atomic_save(conf_path(), buf);
        free(buf);
        if (ok && !sim())
            persist();
        return ok;
    }
    char *buf = NULL;
    size_t len = 0;
    FILE *out = open_memstream(&buf, &len);
    if (!out)
        return false;
    Json *section, *item;
    cJSON_ArrayForEach(section, cfg) {
        const char *name = section->string;
        fprintf(out, "config %s 'line0%s%s'\n", name, section == cfg->child ? "" : "_",
                section == cfg->child ? "" : name);
        cJSON_ArrayForEach(item, section)
            fprintf(out, "\toption %s '%s'\n", item->string, item->valuestring);
        fputc('\n', out);
    }
    bool ok = !fclose(out) && atomic_save(conf_path(), buf);
    free(buf);
    if (ok && !sim())
        persist();
    return ok;
}

static char *read_all(FILE *f) {
    if (!f)
        return NULL;
    size_t limit = 1024 * 1024;
    char *buf = malloc(limit + 1);
    if (!buf)
        return NULL;
    size_t n = fread(buf, 1, limit, f);
    if (n == limit || ferror(f)) {
        free(buf);
        return NULL;
    }
    buf[n] = 0;
    return buf;
}
static bool truth(Json *j, const char *key) {
    return cJSON_IsTrue(get(j, key)) || !strcmp(value(j, key), "true");
}
static Json *router(const char *method, const char *id, const char *body, const char *auth) {
    char path[96];
    snprintf(path, sizeof(path), "interface/vlan%s%s", id ? "/" : "", id ? id : "");
    char *buf = malloc(1024 * 1024);
    if (!buf)
        return NULL;
    char *data = rest_request(method, body, path, auth, buf, 1024 * 1024);
    Json *result = NULL;
    if (data)
        result = !strcmp(method, "GET") ? cJSON_ParseWithOpts(data, NULL, 1) : cJSON_CreateTrue();
    free(buf);
    return result;
}
static Json *vlans(const char *auth) {
    if (sim()) {
        FILE *f = fopen(vlan_path(), "re");
        if (!f)
            return errno == ENOENT ? cJSON_CreateArray() : NULL;
        char *data = read_all(f);
        fclose(f);
        Json *rows = data ? cJSON_ParseWithOpts(data, NULL, 1) : NULL;
        free(data);
        if (cJSON_IsArray(rows))
            return rows;
        cJSON_Delete(rows);
        return NULL;
    }
    Json *list = router("GET", NULL, "", auth), *row;
    if (!cJSON_IsArray(list)) {
        cJSON_Delete(list);
        return NULL;
    }
    Json *rows = cJSON_CreateArray();
    cJSON_ArrayForEach(row, list) {
        if (strcmp(value(row, "interface"), "pon1"))
            continue;
        Json *v = cJSON_CreateObject();
        cJSON_AddItemToArray(rows, v);
        str(v, "id", value(row, ".id"));
        str(v, "interface", "pon1");
        str(v, "name", value(row, "name"));
        num(v, "vlan_id", atoi(value(row, "vlan-id")));
        flag(v, "running", truth(row, "running"));
        flag(v, "disabled", truth(row, "disabled"));
        flag(v, "use_service_tag", truth(row, "use-service-tag"));
    }
    cJSON_Delete(list);
    return rows;
}
static int change_vlan(Json *rows, Json *body, const char *id, const char *auth) {
    Json *row, *result = NULL;
    if (id) {
        if (*id != '*' || !id[1] || strlen(id) > 17 || !hex(id + 1, strlen(id + 1)))
            return 400;
        cJSON_ArrayForEach(row, rows) if (!strcmp(id, value(row, "id")) &&
                                          !strcmp(value(row, "interface"), "pon1")) break;
        if (!row)
            return 404;
        if (sim())
            cJSON_Delete(cJSON_DetachItemViaPointer(rows, row));
        else
            result = router("DELETE", id, "", auth);
    } else {
        Json *vid = get(body, "vlan_id");
        if (!cJSON_IsNumber(vid) || vid->valueint != vid->valuedouble || vid->valueint < 1 ||
            vid->valueint > 4094)
            return 400;
        int n = vid->valueint;
        char name[64], key[32], json[180];
        const char *input = value(body, "name");
        if (get(body, "name") && !cJSON_IsString(get(body, "name")))
            return 400;
        if (strlen(input) >= sizeof(name) ||
            input[strspn(input,
                         "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")])
            return 400;
        if (*input)
            strcpy(name, input);
        else
            snprintf(name, sizeof(name), "pon1.%d", n);
        unsigned next = 1;
        cJSON_ArrayForEach(row, rows) {
            if (!strcmp(value(row, "name"), name) || cJSON_GetNumberValue(get(row, "vlan_id")) == n)
                return 409;
            unsigned index;
            if (sscanf(value(row, "id"), "*%x", &index) == 1 && index >= next)
                next = index + 1;
        }
        if (sim()) {
            snprintf(key, sizeof(key), "*%X", next);
            row = cJSON_CreateObject();
            cJSON_AddItemToArray(rows, row);
            str(row, "id", key);
            str(row, "name", name);
            str(row, "interface", "pon1");
            num(row, "vlan_id", n);
            flag(row, "disabled", false);
            flag(row, "running", true);
            flag(row, "use_service_tag", false);
        } else {
            snprintf(json, sizeof(json),
                     "{\"name\":\"%s\",\"vlan-id\":\"%d\",\"interface\":\"pon1\"}", name, n);
            result = router("PUT", NULL, json, auth);
        }
    }
    if (!sim()) {
        if (!result)
            return 503;
        cJSON_Delete(result);
        return 200;
    }
    char *data = cJSON_PrintUnformatted(rows);
    bool ok = data && atomic_save(vlan_path(), data);
    free(data);
    return ok ? 200 : 503;
}

static char scenario[24];
static Json *events;
static unsigned sequence;
static counter started;
static counter mono_sec(void) { return now_ms() / 1000; }
static double cleared;
static const char *line_mode(Json *cfg) {
    const char *mode = value(get(cfg, "xpon"), "mode");
    if (!strcmp(scenario, "disabled"))
        return "";
    if (!strcmp(scenario, "epon_registered"))
        return !strncmp(mode, "epon", 4) ? mode : "epon-10g-1g";
    if (*scenario && *mode != 'x')
        return "xgpon";
    return mode;
}
static void event(const char *proto, const char *level, const char *message) {
    if (!events)
        events = cJSON_CreateArray();
    if (cJSON_GetArraySize(events) >= 64)
        cJSON_DeleteItemFromArray(events, 0);
    Json *e = cJSON_CreateObject();
    cJSON_AddItemToArray(events, e);
    num(e, "seq", ++sequence);
    num(e, "ts", time(NULL));
    str(e, "proto", proto);
    str(e, "level", level);
    str(e, "message", message);
}
static void transition(Json *cfg, const char *reason) {
    started = mono_sec();
    const char *mode = line_mode(cfg);
    event("line", "info", reason);
    if (!*mode)
        event("PHY", "info", "Transmitter gated • line disabled");
    else if (!strcmp(scenario, "los_alarm"))
        event("PHY", "error", "Loss of optical signal • waiting for downstream sync");
    else if (!strncmp(mode, "epon", 4)) {
        event("MPCP", "info", "REGISTER_ACK sent • LLID 0x0102, channel 0");
        event("OAM", "info",
              !strcmp(value(get(cfg, "oam"), "operator"), "ctc")
                  ? "CTC discovery complete • version 3.0"
                  : "IEEE 802.3ah discovery complete");
    } else {
        event("PLOAM", "info", "Serial number exchange • ranging in progress");
        if (strcmp(scenario, "o2_ranging")) {
            event("PLOAM", "info", "ONU-ID 17 assigned • entered O5");
            event("OMCI", "info", "MIB upload complete • T-CONT 1 assigned Alloc-ID 1024");
            event("OMCI", "info", "GEM port 1025 provisioned • service ready");
        }
    }
}
static void set_number(Json *j, const char *key, double v) {
    cJSON_ReplaceItemInObjectCaseSensitive(j, key, cJSON_CreateNumber(v));
}
static Json *gem(Json *dp, Json *id, Json *alloc, Json *vlan, Json *rx, Json *tx) {
    Json *g = cJSON_CreateObject();
    cJSON_AddItemToArray(get(dp, "gems"), g);
    copy(g, "gem_id", id);
    copy(g, "alloc_id", alloc);
    copy(g, "vlan", vlan);
    copy(g, "rx_pkts", rx);
    copy(g, "tx_pkts", tx);
    str(g, "direction", "bidirectional");
    return g;
}
static void simulate(Json *cfg, Json *line, Json *opt, Json *agent, Json *dp, Json *hw) {
    static unsigned tick;
    if (!started)
        transition(cfg, "Simulator initialized");
    const char *mode = line_mode(cfg);
    bool enabled = *mode, ep = *mode == 'e', los = !strcmp(scenario, "los_alarm"),
         ranging = !strcmp(scenario, "o2_ranging");
    bool online = enabled && !los && !ranging;
    double jitter = ((int)(tick++ % 3) - 1) * 0.1;
    str(line, "state",
        !enabled  ? "Disabled"
        : los     ? "O1"
        : ranging ? "O3"
        : ep      ? "MPCP Registered"
                  : "O5");
    str(line, "state_desc",
        !enabled  ? "Laser off"
        : los     ? "LOS"
        : ranging ? "Serial Number / Ranging"
                  : "Online");
    flag(line, "optical_signal", !los);
    if (online && !ep)
        num(line, "onu_id", 17);
    else
        cJSON_AddNullToObject(line, "onu_id");
    if (online && ep)
        num(line, "llid", 258);
    else
        cJSON_AddNullToObject(line, "llid");
    num(line, "uptime_s", mono_sec() - started);
    num(opt, "rx_power_dbm", !enabled ? -19.4 : los ? -40 : -18.6 + jitter);
    if (enabled && !los)
        num(opt, "tx_power_dbm", 2.4 + jitter);
    else
        cJSON_AddNullToObject(opt, "tx_power_dbm");
    num(opt, "temperature_c", 44.2 + jitter * 2);
    num(opt, "bias_ma", enabled && !los ? 14.8 : 0);
    num(opt, "voltage_v", 3.29);
    flag(agent, "running", enabled);
    flag(agent, "connected", online);
    flag(agent, "synced", online);
    num(agent, "me_count", online && !ep ? 148 : 0);
    if (ep && !strcmp(value(get(cfg, "oam"), "operator"), "ctc"))
        str(agent, "ctc_version", "3.0");
    else
        cJSON_AddNullToObject(agent, "ctc_version");
    flag(dp, "pon1_link", online);
    num(dp, "ppe_pon_flows", online ? 38 : 0);
    num(dp, "pon1_rx_mbps", online ? 324.8 + 10 * jitter : 0);
    num(dp, "pon1_tx_mbps", online ? 58.2 + 5 * jitter : 0);
    str(hw, "factory_sn", "FHTT12345678");
    str(hw, "base_mac", "02:75:81:00:00:01");
    flag(hw, "bosa_calibration_ok", true);
    if (!online)
        return;
    Json *rows = vlans(NULL), *v = rows ? rows->child : NULL;
    int i = 0;
    do {
        Json *g = gem(dp, NULL, NULL, get(v, "vlan_id"), NULL, NULL);
        if (ep) {
            num(g, "llid", 258);
            num(g, "channel", 0);
        } else {
            set_number(g, "gem_id", 1025 + i);
            set_number(g, "alloc_id", 1024 + i);
            num(g, "tcont", 1 + i);
        }
        num(g, "pbit", i ? 5 : 0);
        set_number(g, "rx_pkts", 182349 + tick * 350 + i);
        set_number(g, "tx_pkts", 73210 + tick * 112 + i);
        i++;
        if (v)
            v = v->next;
    } while (v || (!ep && i < 2));
    cJSON_Delete(rows);
}

// Child arguments are fixed, never interpreted as shell source.
static char *capture(char *const argv[]) {
    if (access(argv[0], X_OK))
        return NULL;
    int pipefd[2], status;
    if (pipe2(pipefd, O_CLOEXEC))
        return NULL;
    pid_t pid = fork();
    if (!pid) {
        dup2(pipefd[1], STDOUT_FILENO);
        alarm(12);
        execv(argv[0], argv);
        _exit(127);
    }
    close(pipefd[1]);
    FILE *f = fdopen(pipefd[0], "r");
    char *data = read_all(f);
    if (f)
        fclose(f);
    else
        close(pipefd[0]);
    if (pid < 0 || waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status)) {
        free(data);
        return NULL;
    }
    return data;
}
static char *pond(char *command) {
    if (zte_backend()) {
        char ctl[PATH_MAX], cpath[PATH_MAX];
        snprintf(ctl, sizeof(ctl), "%szte-ponctl", zte_base());
        snprintf(cpath, sizeof(cpath), "%s", conf_path());
        if (!strcmp(command, "status"))
            return capture((char *[]){ctl, "-c", cpath, "-s", "/ram/zte-pond.sock", "status", "--json", NULL});
        if (!strcmp(command, "optical"))
            return NULL;
        if (!strcmp(command, "datapath"))
            return capture((char *[]){ctl, "-c", cpath, "-s", "/ram/zte-pond.sock", "datapath", NULL});
        if (!strcmp(command, "events"))
            return NULL;
    }
    return capture((char *[]){BASE "bin/airoha-pond", command, "--line", "line0", NULL});
}
static char last_apply_error[512];

static void read_apply_log(void) {
    last_apply_error[0] = 0;
    FILE *f = fopen("/ram/pon-apply.log", "re");
    if (!f)
        return;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    if (sz > (long)sizeof(last_apply_error) - 1)
        fseek(f, sz - ((long)sizeof(last_apply_error) - 1), SEEK_SET);
    else
        fseek(f, 0, SEEK_SET);
    size_t n = fread(last_apply_error, 1, sizeof(last_apply_error) - 1, f);
    last_apply_error[n] = 0;
    fclose(f);
}

static bool apply(char *action) {
    char shell[PATH_MAX], script[PATH_MAX];
    snprintf(shell, sizeof(shell), "%s", env("PON_SHELL", "/pckg/option/bin/sh"));
    snprintf(script, sizeof(script), "%sapply.sh", zte_backend() ? zte_base() : BASE);
    char *data = capture((char *[]){shell, script, action, NULL});
    if (!data) {
        read_apply_log();
        return false;
    }
    free(data);
    last_apply_error[0] = 0;
    started = mono_sec();
    cleared = 0;
    return true;
}

static bool read_line_file(const char *path, char *buf, size_t size) {
    FILE *f = fopen(path, "re");
    if (!f)
        return false;
    bool ok = fgets(buf, size, f) != NULL;
    fclose(f);
    if (!ok)
        return false;
    size_t len = strlen(buf);
    while (len && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
        buf[--len] = 0;
    return len > 0;
}

static bool find_frontend_dir(char *out, size_t size) {
    static const char *const patterns[] = {
        "/sys/bus/i2c/drivers/airoha-paged-bosa/*-*",
        "/sys/bus/i2c/drivers/airoha-en7572/*-*",
    };
    for (size_t p = 0; p < COUNT(patterns); p++) {
        glob_t paths = {0};
        glob(patterns[p], 0, NULL, &paths);
        for (size_t i = 0; i < paths.gl_pathc; i++) {
            char probe[300];
            snprintf(probe, sizeof(probe), "%s/model", paths.gl_pathv[i]);
            if (!access(probe, R_OK)) {
                snprintf(out, size, "%s", paths.gl_pathv[i]);
                globfree(&paths);
                return true;
            }
        }
        globfree(&paths);
    }
    return false;
}

static void read_sysfs_ddm(const char *dir, Json *opt, Json *hw, bool fill_opt, bool diag) {
    char path[300], line[128];
    if (diag) {
        snprintf(path, sizeof(path), "%s/calibration", dir);
        if (read_line_file(path, line, sizeof(line)))
            flag(hw, "bosa_calibration_ok", !strcmp(line, "ready"));
    }
    if (!fill_opt)
        return;
    snprintf(path, sizeof(path), "%s/ddm", dir);
    FILE *f = fopen(path, "re");
    if (!f)
        return;
    long temp = 0, volt = 0, bias = 0, txp = 0, rxp = 0;
    bool has_temp = false, has_volt = false, has_bias = false, has_txp = false, has_rxp = false;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "temperature_8472=%ld", &temp) == 1) has_temp = true;
        else if (sscanf(line, "voltage_8472=%ld", &volt) == 1) has_volt = true;
        else if (sscanf(line, "tx_bias_8472=%ld", &bias) == 1) has_bias = true;
        else if (sscanf(line, "tx_power_8472=%ld", &txp) == 1) has_txp = true;
        else if (sscanf(line, "rx_power_8472=%ld", &rxp) == 1) has_rxp = true;
    }
    fclose(f);
    if (has_temp) {
        cJSON_DeleteItemFromObjectCaseSensitive(opt, "temperature_c");
        num(opt, "temperature_c", temp / 256.0);
    }
    if (has_volt) {
        cJSON_DeleteItemFromObjectCaseSensitive(opt, "voltage_v");
        num(opt, "voltage_v", volt * 0.0001);
    }
    if (has_bias) {
        cJSON_DeleteItemFromObjectCaseSensitive(opt, "bias_ma");
        num(opt, "bias_ma", bias * 0.002);
    }
    if (has_txp) {
        cJSON_DeleteItemFromObjectCaseSensitive(opt, "tx_power_dbm");
        num(opt, "tx_power_dbm", txp <= 0 ? -40.0 : 10.0 * log10((double)txp) - 40.0);
    }
    if (has_rxp) {
        cJSON_DeleteItemFromObjectCaseSensitive(opt, "rx_power_dbm");
        num(opt, "rx_power_dbm", rxp <= 0 ? -40.0 : 10.0 * log10((double)rxp) - 40.0);
    }
}
static void live_events(Json *out, const char *proto) {
    char *data = pond("events"), *p = data, *row;
    while (p && (row = strsep(&p, "\n"))) {
        Json *item = cJSON_Parse(row);
        if (!item)
            continue;
        if (cJSON_GetNumberValue(get(item, "sequence")) > cleared) {
            Json *e = cJSON_CreateObject();
            cJSON_AddItemToArray(out, e);
            copy(e, "seq", get(item, "sequence"));
            num(e, "ts", cJSON_GetNumberValue(get(item, "timestamp_ms")) / 1000);
            str(e, "proto", proto);
            str(e, "level", value(item, "kind"));
            str(e, "message", value(item, "message"));
        }
        cJSON_Delete(item);
    }
    free(data);
}
static void factory(Json *hw) {
    glob_t paths = {0};
    glob("/sys/class/ubi/ubi*_*/name", 0, NULL, &paths);
    char mac[18] = "", sn[17] = "";
    for (size_t i = 0; i < paths.gl_pathc; i++) {
        char *path = paths.gl_pathv[i], name[64];
        FILE *f = fopen(path, "re");
        if (!f)
            continue;
        bool match = fscanf(f, "%63s", name) == 1 && !strcmp(name, "factory");
        fclose(f);
        if (!match)
            continue;
        *strrchr(path, '/') = 0;
        snprintf(name, sizeof(name), "/dev/%s", strrchr(path, '/') + 1);
        unsigned char block[24];
        int fd = open(name, O_RDONLY | O_CLOEXEC);
        if (fd < 0)
            continue;
        if (pread(fd, block, sizeof(block), 0x2000) == sizeof(block)) {
            for (int k = 0; k < 6; k++)
                sprintf(mac + k * 3, "%02X%s", block[k], k == 5 ? "" : ":");
            for (int k = 0; k < 8; k++)
                sprintf(sn + k * 2, "%02X", block[16 + k]);
        }
        close(fd);
        break;
    }
    globfree(&paths);
    str(hw, "factory_sn", sn);
    str(hw, "base_mac", mac);
}
static void rates(Json *dp, const char *dir) {
    static counter last, bytes[2];
    counter now = now_ms();
    const char *names[] = {"rx", "tx"};
    for (int i = 0; i < 2; i++) {
        char path[256], key[32];
        snprintf(path, sizeof(path), "%s/statistics/%s_bytes", dir, names[i]);
        snprintf(key, sizeof(key), "pon1_%s_mbps", names[i]);
        FILE *f = fopen(path, "re");
        counter current;
        if (f && fscanf(f, "%llu", &current) == 1) {
            if (last && now > last)
                num(dp, key, delta(current, bytes[i]) * 0.008 / (now - last));
            else
                cJSON_AddNullToObject(dp, key);
            bytes[i] = current;
        } else
            cJSON_AddNullToObject(dp, key);
        if (f)
            fclose(f);
    }
    last = now;
}
static bool control_available(void) {
    if (zte_backend()) {
        char path[PATH_MAX];
        snprintf(path, sizeof(path), "%sapply.sh", zte_base());
        return sim() || access(path, X_OK) == 0;
    }
    return sim() || (!access(BASE "bin/ponctl", X_OK) && !access(BASE "apply.sh", R_OK));
}

static void zte_lof(Json *line, Json *driver) {
    Json *sync = get(driver, "ds_synced");
    double n = cJSON_GetNumberValue(sync);
    const char *s = value(driver, "ds_synced");
    if (cJSON_IsTrue(sync) || n == 1 || !strcmp(s, "1") || !strcmp(s, "true"))
        str(line, "lof", "0");
    else if (cJSON_IsFalse(sync) || n == 0 || !strcmp(s, "0") || !strcmp(s, "false"))
        str(line, "lof", "1");
    else
        cJSON_AddNullToObject(line, "lof");
}

static Json *zte_gem_slot(Json *snapshot, Json *id) {
    Json *slot;
    cJSON_ArrayForEach(slot, get(get(snapshot, "l2br"), "slots")) {
        if (cJSON_GetNumberValue(get(slot, "gem_id")) == cJSON_GetNumberValue(id))
            return slot;
    }
    return NULL;
}

static void live(Json *out, Json *line, Json *opt, Json *agent, Json *dp, Json *hw, bool diag) {
    const char *mode = value(line, "mode");
    bool ep = *mode == 'e';
    char ctl[PATH_MAX], cpath[PATH_MAX];
    snprintf(ctl, sizeof(ctl), "%szte-ponctl", zte_base());
    snprintf(cpath, sizeof(cpath), "%s", conf_path());
    char *data = *mode ? (zte_backend() ? capture((char *[]){ctl, "-c", cpath, "-s", "/ram/zte-pond.sock", "status", "--json", NULL})
                                        : capture((char *[]){BASE "bin/ponctl", "status", "--json", NULL})) : NULL;
    Json *snapshot = data ? cJSON_Parse(data) : NULL;
    free(data);
    Json *a = NULL;
    if (zte_backend()) {
        Json *ps = get(snapshot, "pond");
        a = cJSON_IsObject(ps) ? cJSON_Duplicate(ps, 1) : NULL;
    } else {
        data = *mode ? pond("status") : NULL;
        a = data ? cJSON_Parse(data) : NULL;
        free(data);
    }
    Json *zte_optical = NULL;
    if (zte_backend() && snapshot) {
        Json *driver = get(snapshot, "driver"), *optical = get(snapshot, "optical"),
             *datapath = get(snapshot, "datapath"), *pond_status = get(snapshot, "pond");
        if (cJSON_IsObject(zte_optical))
            optical = zte_optical;
        if (cJSON_IsObject(driver)) {
            copy(line, "onu_state", get(driver, "onu_state"));
            if (*value(driver, "mode"))
                cJSON_SetValuestring(get(line, "mode"), value(driver, "mode"));
            copy(line, "los", get(driver, "rx_los"));
            zte_lof(line, driver);
            copy(line, "onu_id", get(driver, "onu_id_num"));
            copy(line, "gem", get(pond_status, "gem_port_count"));
            copy(line, "tcont", get(pond_status, "tcont_count"));
            copy(line, "llid", get(driver, "epon") ? get(get(driver, "epon"), "assigned_llid") : NULL);
            copy(line, "counters", get(driver, "omci_rx_cnt"));
        }
        if (cJSON_IsObject(optical)) {
            copy(opt, "temperature_c", get(optical, "temp_c"));
            copy(opt, "voltage_v", get(optical, "vcc_v"));
            copy(opt, "bias_ma", get(optical, "tx_bias_ma"));
            copy(opt, "tx_power_dbm", get(optical, "tx_power_dbm"));
            copy(opt, "rx_power_dbm", get(optical, "rx_power_dbm"));
            const char *chip = value(optical, "calib_chip");
            if (!*chip || !strcmp(chip, "unknown"))
                chip = value(optical, "chip");
            if (!*chip || !strcmp(chip, "unknown"))
                chip = "GN28L97";
            cJSON_SetValuestring(get(opt, "frontend_model"), chip);
            cJSON_SetValuestring(get(hw, "frontend"), chip);
        }
        if (cJSON_IsObject(datapath)) {
            copy(dp, "tcont", get(datapath, "tcont"));
        }
        if (cJSON_IsObject(pond_status))
            copy(agent, "status", get(pond_status, "backend_state"));
    }
    Json *reg = get(snapshot, "registration"), *front = get(snapshot, "frontend"),
         *phy = get(snapshot, "line");
    if (zte_backend() && snapshot) {
        reg = get(snapshot, "driver");
        front = zte_optical ? zte_optical : get(snapshot, "optical");
        phy = get(snapshot, "driver");
    }
    bool connected = truth(a, "channel_available"),
         link = ep ? truth(reg, "llid_valid") : !strcmp(value(reg, "onu_state"), "O5");
    if (zte_backend()) {
        link = cJSON_GetNumberValue(get(reg, "onu_state_num")) == 5 ||
               !strncmp(value(reg, "onu_state"), "O5", 2);
        connected = truth(a, "channel_available") ||
                    !strcmp(value(reg, "service_ready"), "1") || link;
    }
    char fdir[256] = "", fmodel[64] = "";
    bool has_frontend = find_frontend_dir(fdir, sizeof(fdir));
    if (has_frontend) {
        char mpath[300];
        snprintf(mpath, sizeof(mpath), "%s/model", fdir);
        if (read_line_file(mpath, fmodel, sizeof(fmodel))) {
            cJSON_SetValuestring(get(opt, "frontend_model"), fmodel);
            cJSON_SetValuestring(get(hw, "frontend"), fmodel);
        }
    }
    flag(out, "available", snapshot || has_frontend || !access("/sys/class/net/pon1/xpon", R_OK));
    const char *raw_state = !*mode       ? "Disabled"
                            : !snapshot  ? "Unavailable"
                            : ep && link ? "MPCP Registered"
                                         : value(reg, ep ? "mpcp_state" : "onu_state");
    char state_buf[32];
    const char *state = raw_state;
    if (zte_backend() && !ep && raw_state[0] == 'O' && raw_state[1] >= '1' && raw_state[1] <= '7') {
        snprintf(state_buf, sizeof(state_buf), "O%c", raw_state[1]);
        state = state_buf;
    }
    str(line, "state", state);
    bool has_signal = zte_backend() ? !strcmp(value(reg, "rx_los"), "0")
                                    : truth(phy, "optical_signal");
    str(line, "state_desc",
        !*mode      ? "Laser off"
        : !snapshot ? "Driver unavailable"
        : !has_signal ? "LOS"
        : link        ? "Online"
                      : value(phy, zte_backend() ? "init_stage" : "lifecycle"));
    if (zte_backend()) {
        flag(line, "optical_signal", has_signal);
    } else {
        copy(line, "optical_signal", get(phy, "optical_signal"));
        copy(line, "onu_id", get(reg, "onu_id"));
        copy(line, "llid", get(reg, "llid"));
    }
    if (link && !started)
        started = mono_sec();
    if (!link)
        started = 0;
    num(line, "uptime_s", started ? mono_sec() - started : 0);
    if (!zte_backend()) {
        copy(opt, "rx_power_dbm", get(front, "rx_power_dbm"));
        copy(opt, "tx_power_dbm", get(front, "tx_power_dbm"));
        copy(opt, "temperature_c", get(front, "temperature_celsius"));
        copy(opt, "voltage_v", get(front, "voltage_volts"));
        copy(opt, "bias_ma", get(front, "tx_bias_ma"));
    }
    if (has_frontend && !front)
        read_sysfs_ddm(fdir, opt, hw, true, false);
    flag(agent, "running", a != NULL);
    flag(agent, "connected", connected);
    flag(agent, "synced",
         connected && (ep ? truth(a, "ieee_discovery_completed")
                          : truth(get(snapshot, "datapath"), "service_ready")));
    Json *ctc = get(a, "ctc_version");
    if (cJSON_IsNumber(ctc)) {
        char version[16];
        snprintf(version, sizeof(version), "%x.%x", (ctc->valueint >> 4) & 15, ctc->valueint & 15);
        str(agent, "ctc_version", version);
    } else
        cJSON_AddNullToObject(agent, "ctc_version");
    copy(agent, "me_count", get(a, "me_count") ? get(a, "me_count") : get(a, "mib_count"));
    flag(dp, "pon1_link", link);
    int flows = pon_flows();
    if (flows >= 0)
        num(dp, "ppe_pon_flows", flows);
    else
        cJSON_AddNullToObject(dp, "ppe_pon_flows");
    glob_t paths = {0};
    glob("/sys/class/net/*/xpon", 0, NULL, &paths);
    if (paths.gl_pathc) {
        char *dir = paths.gl_pathv[0], path[256], sn[64];
        snprintf(path, sizeof(path), "%s/active_serial_number", dir);
        FILE *f = fopen(path, "re");
        if (f && fscanf(f, "%63s", sn) == 1)
            cJSON_SetValuestring(get(line, "serial_number"), sn);
        if (f)
            fclose(f);
        *strrchr(dir, '/') = 0;
        rates(dp, dir);
    } else if (zte_backend()) {
        glob_t zpaths = {0};
        glob("/sys/bus/platform/drivers/zx279133-pon/*/net/*", 0, NULL, &zpaths);
        if (zpaths.gl_pathc)
            rates(dp, zpaths.gl_pathv[0]);
        else {
            cJSON_AddNullToObject(dp, "pon1_rx_mbps");
            cJSON_AddNullToObject(dp, "pon1_tx_mbps");
        }
        globfree(&zpaths);
    } else {
        cJSON_AddNullToObject(dp, "pon1_rx_mbps");
        cJSON_AddNullToObject(dp, "pon1_tx_mbps");
    }
    globfree(&paths);
    bool zte = zte_backend();
    Json *rows = zte ? get(get(snapshot, "datapath"), "candidates") : NULL;
    if (!ep && (rows || (a && connected))) {
        Json *graph = NULL, *candidate;
        if (!rows) {
            char *raw = pond("datapath");
            graph = raw ? cJSON_Parse(raw) : NULL;
            free(raw);
            rows = get(graph, "candidates");
        }
        bool single = cJSON_GetArraySize(rows) == 1;
        cJSON_ArrayForEach(candidate, rows) {
            Json *vid = get(candidate, "vlan_id");
            Json *id = get(candidate, "gem_id"), *tcont = get(candidate, "tcont");
            // Airoha only exposes aggregate XGEM counters. ZTE monitors each direction separately.
            Json *counts = single && !zte ? get(snapshot, "counters") : NULL;
            Json *rx = get(counts, "xgem_rx"), *tx = get(counts, "xgem_tx");
            if (zte) {
                Json *slot = zte_gem_slot(snapshot, id);
                if (!cJSON_IsNumber(tcont))
                    tcont = get(slot, "tcont_idx");
                if (cJSON_GetNumberValue(get(slot, "rx_mon_slot")) >= 0)
                    rx = get(slot, "drsmt_rx_pkts");
                if (cJSON_GetNumberValue(get(slot, "tx_mon_slot")) >= 0)
                    tx = get(slot, "ugem_tx_pkts");
            }
            Json *g = gem(dp, id, get(candidate, "alloc_id"),
                          cJSON_GetNumberValue(vid) == 65535 ? NULL : vid, rx, tx);
            copy(g, "tcont", tcont);
            if (truth(candidate, "multicast"))
                cJSON_SetValuestring(get(g, "direction"), "downstream");
            Json *pbit = get(candidate, "pbit_mask");
            int mask = pbit ? pbit->valueint : 0;
            char bits[17] = {0};
            for (int bit = 0; bit < 8; bit++)
                if (mask & (1 << bit))
                    sprintf(bits + strlen(bits), "%s%d", *bits ? "," : "", bit);
            str(g, "pbit", *bits ? bits : "—");
        }
        cJSON_Delete(graph);
    }
    if (!cJSON_GetArraySize(get(dp, "gems")) &&
        (cJSON_IsNumber(get(a, "active_gem_id")) || truth(reg, "llid_valid"))) {
        Json *c = ep ? NULL : get(snapshot, "counters");
        Json *g =
            gem(dp, get(a, "active_gem_id"), get(a, "active_alloc_id"),
                cJSON_GetArrayItem(get(a, "vlan_ids"), 0), get(c, "xgem_rx"), get(c, "xgem_tx"));
        if (ep) {
            copy(g, "llid", get(reg, "llid"));
            num(g, "channel", 0);
        }
        cJSON_AddNullToObject(g, "tcont");
        cJSON_AddNullToObject(g, "pbit");
    }
    if (diag) {
        factory(hw);
        if (get(front, "calibration"))
            flag(hw, "bosa_calibration_ok", !strcmp(value(front, "calibration"), "ready"));
        else if (has_frontend)
            read_sysfs_ddm(fdir, opt, hw, false, true);
        if (!get(hw, "bosa_calibration_ok"))
            cJSON_AddNullToObject(hw, "bosa_calibration_ok");
        if (*last_apply_error)
            str(hw, "last_apply_error", last_apply_error);
        live_events(cJSON_AddArrayToObject(out, "events"), value(agent, "protocol"));
    }
    cJSON_Delete(snapshot);
    cJSON_Delete(a);
    cJSON_Delete(zte_optical);
}
static Json *snapshot(Json *cfg, bool diag, bool privileged) {
    Json *out = cJSON_CreateObject(), *line = obj(out, "line"), *opt = obj(out, "optical"),
         *agent = obj(out, "agent"), *dp = obj(out, "datapath"), *hw = obj(out, "hardware");
    Json *x = get(cfg, "xpon");
    const char *mode = line_mode(cfg);
    flag(out, "sim_mode", sim());
    flag(out, "control_available", control_available());
    str(out, "platform", zte_backend() ? "zte" : "airoha");
    str(line, "device", value(x, "device"));
    str(line, "netdev", "pon1");
    str(line, "mode", mode);
    const char *sn = value(x, "serial_number");
    str(line, "serial_number", !*sn && sim() ? "FHTT12345678" : sn);
    str(line, "registration_id", privileged ? value(x, "registration_id") : "");
    str(opt, "frontend_model", sim() ? "EN7572" : "Unavailable");
    str(hw, "frontend", sim() ? "EN7572" : "Unavailable");
    str(agent, "protocol", !*mode ? "none" : *mode == 'e' ? "oam" : "omci");
    cJSON_AddArrayToObject(dp, "gems");
    if (sim()) {
        flag(out, "available", true);
        simulate(cfg, line, opt, agent, dp, hw);
        if (diag)
            copy(out, "events", events);
    } else
        live(out, line, opt, agent, dp, hw, diag);
    if (!diag)
        cJSON_DeleteItemFromObject(out, "hardware");
    return out;
}

static int action(Json *cfg, Json *body) {
    const char *cmd = value(body, "action");
    if (!strcmp(cmd, "clear_events")) {
        if (sim()) {
            cJSON_Delete(events);
            events = cJSON_CreateArray();
            if (!started)
                started = mono_sec();
        } else {
            char *data = pond("status");
            Json *a = data ? cJSON_Parse(data) : NULL;
            free(data);
            if (!a)
                return 503;
            cleared = cJSON_GetNumberValue(get(a, "event_sequence"));
            cJSON_Delete(a);
        }
    } else if (!strcmp(cmd, "retrain") || !strcmp(cmd, "restart_agent")) {
        if (sim())
            transition(cfg,
                       !strcmp(cmd, "retrain") ? "Line retrained" : "Protocol agent restarted");
        else if (!apply((char *)cmd))
            return 503;
    } else if (sim() && !strcmp(cmd, "sim_scenario")) {
        const char *name = value(body, "scenario");
        if (strcmp(name, "o5_online") && strcmp(name, "los_alarm") && strcmp(name, "o2_ranging") &&
            strcmp(name, "epon_registered") && strcmp(name, "disabled"))
            return 400;
        strcpy(scenario, name);
        transition(cfg, "Simulation scenario changed");
    } else
        return 400;
    return 200;
}
static int dispatch(const char *route, const char *auth, Json *body, Json **response) {
    bool status = !strcmp(route, "GET /api/pon/status"),
         diag = !strcmp(route, "GET /api/pon/diagnostics");
    bool list = !strcmp(route, "GET /api/pon/vlans"), add = !strcmp(route, "POST /api/pon/vlans");
    const char prefix[] = "DELETE /api/pon/vlans?id=";
    const char *id =
        !strncmp(route, prefix, sizeof(prefix) - 1) ? route + sizeof(prefix) - 1 : NULL;
    bool privileged = sim() && !strncmp(route, "GET ", 4);
    if (!privileged && (!status || auth))
        privileged = authorized(auth);
    if (!status && !privileged)
        return 401;
    if ((!strcmp(route, "POST /api/pon/config") || !strcmp(route, "POST /api/pon/action")) &&
        !control_available())
        return 503;
    if (list || add || id) {
        Json *rows = vlans(auth);
        if (!rows)
            return 503;
        if (list) {
            *response = cJSON_CreateObject();
            str(*response, "parent", "pon1");
            cJSON_AddItemToObject(*response, "vlans", rows);
            return 200;
        }
        if (add && !strcmp(value(body, "action"), "delete"))
            id = value(body, "id");
        else if (add && get(body, "action")) {
            cJSON_Delete(rows);
            return 400;
        }
        int code = change_vlan(rows, body, id, auth);
        cJSON_Delete(rows);
        return code;
    }
    Json *cfg = config_load();
    if (!cfg)
        return 503;
    int code = 200;
    if (status || diag)
        *response = snapshot(cfg, diag, privileged);
    else if (!strcmp(route, "GET /api/pon/config"))
        *response = cfg;
    else if (!strcmp(route, "POST /api/pon/config")) {
        Json *previous = cJSON_Duplicate(cfg, true);
        if (!previous)
            code = 503;
        else if (!merge(cfg, body))
            code = 400;
        else if (!save_config(cfg))
            code = 503;
        else if (sim()) {
            scenario[0] = 0;
            transition(cfg, "Configuration applied");
        } else if (!apply("apply")) {
            char saved_err[512];
            snprintf(saved_err, sizeof(saved_err), "%s", last_apply_error);
            if (save_config(previous))
                apply("apply");
            snprintf(last_apply_error, sizeof(last_apply_error), "%s", saved_err);
            *response = cJSON_CreateObject();
            str(*response, "error", *saved_err ? saved_err : "PON apply failed");
            code = 503;
        }
        cJSON_Delete(previous);
        if (code == 200)
            *response = cfg;
    } else if (!strcmp(route, "POST /api/pon/action"))
        code = action(cfg, body);
    else
        code = 404;
    if (*response != cfg)
        cJSON_Delete(cfg);
    return code;
}
int pon_request(const char *route, const char *auth, const char *payload, char **reply) {
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    pthread_mutex_lock(&lock);
    Json *body = NULL, *response = NULL;
    int code = 400;
    if (!strncmp(route, "POST ", 5)) {
        if (strstr(payload, "\\u0000"))
            goto done;
        body = cJSON_ParseWithOpts(payload, NULL, 1);
        if (!cJSON_IsObject(body))
            goto done;
    }
    code = dispatch(route, auth, body, &response);
    if (code == 200 || response) {
        *reply = response ? cJSON_PrintUnformatted(response) : strdup("{\"ok\":true}");
        if (!*reply)
            code = 503;
    }
done:
    cJSON_Delete(response);
    cJSON_Delete(body);
    pthread_mutex_unlock(&lock);
    return code;
}
