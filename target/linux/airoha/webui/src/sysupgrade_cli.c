#include "firmware.h"
#include <sys/reboot.h>

int main(int argc, char **argv) {
    bool check = false, flash = false, keep = true, restart = true;
    const char *compat = NULL, *file = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--check"))
            check = true;
        else if (!strcmp(argv[i], "--flash"))
            flash = true;
        else if (!strcmp(argv[i], "--no-keep"))
            keep = false;
        else if (!strcmp(argv[i], "--no-reboot"))
            restart = false;
        else if (!strcmp(argv[i], "--compat") && i + 1 < argc)
            compat = argv[++i];
        else if (argv[i][0] != '-' && !file)
            file = argv[i];
        else
            goto usage;
    }
    if (!file || check == flash || (flash && compat) || (check && (!keep || !restart)))
        goto usage;
    struct fw_info info;
    bool ok = fw_inspect(file, compat, &info);
    fw_json(stdout, &info);
    puts("");
    fflush(stdout);
    if (!ok || check)
        return !ok;
    int lock = fw_lock();
    if (lock < 0) {
        perror("Upgrade lock");
        return 1;
    }
    const char *error = fw_flash(file, info.sha256, keep);
    if (error)
        fprintf(stderr, "%s\n", error);
    else if (restart) {
        sync();
        if (reboot(RB_AUTOBOOT)) {
            perror("reboot");
            return 1;
        }
    }
    close(lock);
    return error != NULL;
usage:
    fprintf(stderr, "Usage: onutik-sysupgrade --check [--compat STR] FILE\n"
                    "       onutik-sysupgrade --flash [--no-keep] [--no-reboot] FILE\n");
    return 2;
}
