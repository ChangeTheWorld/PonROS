#pragma once
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#ifndef WEBUI_ROOT
#define WEBUI_ROOT ""
#endif
#define SYSFS WEBUI_ROOT "/sys/"
#define PROCFS WEBUI_ROOT "/proc/"
#define PPE SYSFS "kernel/debug/ppe/"
#define ZTE_CTL SYSFS "kernel/debug/zx279133_ros_offload/"
#define DT PROCFS "device-tree/"
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
typedef unsigned long long counter;
static inline counter now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (counter)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
static inline counter delta(counter current, counter old) {
    return current >= old ? current - old : 0;
}
static inline void quote(FILE *out, const char *s) {
    fputc('"', out);
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p < 32)
            fprintf(out, "\\u%04x", *p);
        else {
            if (*p == '"' || *p == '\\')
                fputc('\\', out);
            fputc(*p, out);
        }
    }
    fputc('"', out);
}
static inline const char *l2_control(void) {
    return access(PPE "l2_offload", F_OK) == 0 ? PPE "l2_offload" : PPE "l2_offload_enable";
}
static inline const char *peer_control(void) {
    return access(PPE "wifi_peer_offload", F_OK) == 0 ? PPE "wifi_peer_offload" : PPE "wifi_peer_enable";
}
void init_hardware(void);
struct zte_nnp_stats {
    unsigned bound, up, down, lan, pppoe, ipv4, ipv6, zcam_used, wifi, l2;
    int pending, error;
    bool host_sync;
    counter ms, hw_packets, hw_bytes;
    double mbps, kpps;
};
bool zte_nnp_backend(void);
void zte_collect_nnp(struct zte_nnp_stats *st);
int pon_flows(void);
void init_ports(void);
void ethernet_ports(FILE *out);
void status(FILE *, const char *);
void telemetry(FILE *);
void flows(FILE *, const char *);
void settings(FILE *);
bool authorize(const char *);
void router_info(FILE *, const char *);
void refresh_clients(const char *);
void bridge_endpoint(FILE *, const char *side, const char *mac);
void client_info(FILE *, const char *, const char *, const char *);
