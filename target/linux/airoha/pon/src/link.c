// RouterOS does not ship iproute2.
#include <net/if.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>

int main(int argc, char **argv) {
    struct ifreq req = {0};
    if (argc != 3 || strlen(argv[1]) >= IFNAMSIZ ||
        (strcmp(argv[2], "up") && strcmp(argv[2], "down")))
        return 2;
    strcpy(req.ifr_name, argv[1]);
    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (ioctl(fd, SIOCGIFFLAGS, &req) == 0) {
        if (!strcmp(argv[2], "up"))
            req.ifr_flags |= IFF_UP;
        else
            req.ifr_flags &= ~IFF_UP;
        if (ioctl(fd, SIOCSIFFLAGS, &req) == 0)
            return 0;
    }
    perror(argv[1]);
    return 1;
}
