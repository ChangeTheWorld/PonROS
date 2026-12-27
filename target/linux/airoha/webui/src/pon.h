#pragma once
#include <stddef.h>
int pon_request(const char *route, const char *auth, const char *payload, char **reply);
char *rest_request(const char *method, const char *body, const char *path,
                   const char *auth, char *buf, size_t size);
