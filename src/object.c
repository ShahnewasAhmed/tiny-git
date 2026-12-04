#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <openssl/sha.h>
#include <zlib.h>

#include "utils.h"

int write_object(const char *type, const char *data, size_t len, char out_hex[41])
{
    if (type == NULL || out_hex == NULL || (len > 0 && data == NULL))
    {
        return -1;
    }

    char header[64];
    int header_chars = snprintf(header, sizeof(header), "%s %zu", type, len);
    if (header_chars < 0 || (size_t)(header_chars) >= sizeof(header))
    {
        return -1;
    }
    size_t header_len = header_chars + 1;
    if (len > SIZE_MAX - header_len)
    {
        return -1;
    }
    size_t total = header_len + len;
    unsigned char *buf = malloc(total);
    if (buf == NULL)
    {
        return -1;
    }
    memcpy(buf, header, header_len);
    if (len > 0)
    {
        memcpy(buf + header_len, data, len);
    }
    unsigned char sha[SHA_DIGEST_LENGTH];
    SHA1(buf, total, sha);
    to_hex(sha, out_hex);

    char dir[256];
    char path[512];
    int dir_len = snprintf(dir, sizeof(dir),
                           ".tiny-git/objects/%.2s", out_hex);

    int path_len = snprintf(path, sizeof(path),
                            ".tiny-git/objects/%.2s/%s",
                            out_hex, out_hex + 2);

    if (dir_len < 0 || (size_t)dir_len >= sizeof(dir) ||
        path_len < 0 || (size_t)path_len >= sizeof(path))
    {
        free(buf);
        return -1;
    }

    if (file_exists(path))
    {
        free(buf);
        return 0;
    }
    if (mkdir_p(dir) != 0)
    {
        free(buf);
        return -1;
    }
    uLongf compressed_len = compressBound((uLong)total);
    unsigned char *compressed_buf = malloc(compressed_len);
    if (compressed_buf == NULL)
    {
        free(buf);
        return -1;
    }

    int result = compress(compressed_buf, &compressed_len, buf, (uLong)total);
    if (result != Z_OK)
    {
        free(buf);
        free(compressed_buf);
        return -1;
    }
    FILE *fp = fopen(path, "wb");
    if (fp == NULL)
    {
        perror(path);
        free(buf);
        free(compressed_buf);
        return -1;
    }
    size_t written = fwrite(compressed_buf, 1, (size_t)compressed_len, fp);
    int close_result = fclose(fp);
    if (written != (size_t)compressed_len || close_result != 0)
    {
        free(buf);
        free(compressed_buf);
        return -1;
    }
    free(buf);
    free(compressed_buf);

    return 0;
}