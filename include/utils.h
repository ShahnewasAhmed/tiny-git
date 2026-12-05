#ifndef UTILS_H
#define UTILS_H

int mkdir_p(const char *path);
unsigned char *read_file(const char *path, size_t *out_len);
int file_exists(const char *path);
void to_hex(const unsigned char raw[20], char out[41]);
int from_hex(const char hex[40], unsigned char raw[20]);
int write_atomic(const char *path, const void *data, size_t len);
#endif