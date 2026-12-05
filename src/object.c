#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <openssl/sha.h>
#include <zlib.h>
#include <limits.h>
#include <errno.h>

#include "utils.h"

int read_object(const char *hex, char **type, unsigned char **data, size_t *len)
{
    if (hex == NULL || type == NULL || data == NULL || len == NULL)
    {
        return -1;
    }

    *type = NULL;
    *data = NULL;
    *len = 0;

    if (strlen(hex) != 40)
    {
        fprintf(stderr, "Invalid object hash length\n");
        return -1;
    }

    unsigned char expected_sha[SHA_DIGEST_LENGTH];
    if (from_hex(hex, expected_sha) != 0)
    {
        fprintf(stderr, "Invalid object hash\n");
        return -1;
    }
    char path[256];
    int path_len = snprintf(path, sizeof(path), ".tiny-git/objects/%.2s/%s", hex, hex + 2);
    if (path_len < 0 || (size_t)path_len >= sizeof(path))
    {
        return -1;
    }

    size_t compressed_len;
    unsigned char *compressed = read_file(path, &compressed_len);
    if (compressed == NULL)
    {
        return -1;
    }
    if (compressed_len > ULONG_MAX)
    {
        free(compressed);
        return -1;
    }
    size_t capacity = compressed_len;
    if (capacity < 4096)
    {
        capacity = 4096;
    }
    else if (capacity <= SIZE_MAX / 4)
    {
        capacity *= 4;
    }
    unsigned char *raw = NULL;
    uLongf raw_len = 0;
    int result;
    while (1)
    {
        if (capacity > ULONG_MAX)
        {
            free(compressed);
            free(raw);
            return -1;
        }
        unsigned char *new_raw = realloc(raw, capacity);
        if (new_raw == NULL)
        {
            free(compressed);
            free(raw);
            return -1;
        }
        raw = new_raw;
        raw_len = (uLongf)capacity;

        result = uncompress(raw, &raw_len, compressed, (uLong)compressed_len);
        if (result == Z_OK)
        {
            break;
        }
        if (result != Z_BUF_ERROR || capacity > SIZE_MAX / 2 || capacity > ULONG_MAX / 2)
        {
            free(compressed);
            free(raw);
            return -1;
        }
        capacity *= 2;
    }
    free(compressed);
    unsigned char *separator = memchr(raw, '\0', (size_t)raw_len);
    if (separator == NULL)
    {
        free(raw);
        return -1;
    }
    size_t header_len = (size_t)(separator - raw);
    if ((size_t)raw_len < header_len + 1)
    {
        free(raw);
        return -1;
    }
    unsigned char *space = memchr(raw, ' ', header_len);
    if (space == NULL || space == raw || space == separator - 1)
    {
        free(raw);
        return -1;
    }
    size_t size_text_len = (size_t)(separator - space - 1);
    char *size_text = malloc(size_text_len + 1);
    if (size_text == NULL)
    {
        free(raw);
        return -1;
    }
    memcpy(size_text, space + 1, size_text_len);
    size_text[size_text_len] = '\0';
    for (size_t i = 0; i < size_text_len; i++)
    {
        if (size_text[i] < '0' || size_text[i] > '9')
        {
            free(raw);
            free(size_text);
            return -1;
        }
    }

    errno = 0;
    char *endptr;

    unsigned long long declared_size = strtoull(size_text, &endptr, 10);

    if (errno == ERANGE || *endptr != '\0' ||
        declared_size > SIZE_MAX)
    {
        free(size_text);
        free(raw);
        return -1;
    }

    free(size_text);
    size_t content_len = (size_t)declared_size;
    size_t actual_content_len = (size_t)raw_len - header_len - 1;

    if (content_len != actual_content_len)
    {
        fprintf(stderr, "Object size mismatch\n");
        free(raw);
        return -1;
    }

    size_t type_len = (size_t)(space - raw);
    char *object_type = malloc(type_len + 1);
    if (object_type == NULL)
    {
        free(raw);
        return -1;
    }

    memcpy(object_type, raw, type_len);
    object_type[type_len] = '\0';

    unsigned char *content = malloc(content_len > 0 ? content_len : 1);
    if (content == NULL)
    {
        free(raw);
        free(object_type);
        return -1;
    }

    if (content_len > 0)
    {
        memcpy(content, separator + 1, content_len);
    }
    unsigned char actual_sha[SHA_DIGEST_LENGTH];
    SHA1(raw, (size_t)raw_len, actual_sha);
    if (memcmp(actual_sha, expected_sha, SHA_DIGEST_LENGTH) != 0)
    {
        fprintf(stderr, "Object hash verification failed\n");
        free(object_type);
        free(content);
        free(raw);
        return -1;
    }

    free(raw);
    *type = object_type;
    *len = content_len;
    *data = content;

    return 0;
}

int hash_object(const char *type, const void *data, size_t len, char out_hex[41])
{
    if (type == NULL || out_hex == NULL || (len > 0 && data == NULL))
        return -1;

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

    free(buf);
    return 0;
}

int write_object(const char *type, const void *data, size_t len, char out_hex[41])
{
    if (type == NULL || out_hex == NULL || (len > 0 && data == NULL))
    {
        return -1;
    }

    if (hash_object(type, data, len, out_hex) != 0)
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

    if (total > ULONG_MAX)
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