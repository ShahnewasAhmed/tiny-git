#ifndef OBJECT_H
#define OBJECT_H

#include <stddef.h>

int hash_object(const char *type, const void *data,
                size_t len, char out_hex[41]);

int write_object(const char *type,
                 const void *data,
                 size_t len,
                 char out_hex[41]);

int read_object(const char *hex,
                char **type,
                unsigned char **data,
                size_t *len);

#endif