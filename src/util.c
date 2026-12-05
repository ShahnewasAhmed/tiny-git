#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdlib.h>
#include "utils.h"
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/types.h>
#include <limits.h>

int write_atomic(const char *path, const void *data, size_t len)
{
    char tmp[PATH_MAX];

    int written = snprintf(tmp, sizeof(tmp), "%s.tmp.%d", path, getpid());

    if (written < 0 || (size_t)written >= sizeof(tmp))
        return -1;

    int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0644);

    if (fd < 0)
        return -1;

    const unsigned char *buffer = data;
    size_t offset = 0;

    while (offset < len)
    {
        ssize_t n = write(fd, buffer + offset, len - offset);

        if (n < 0)
        {
            close(fd);
            unlink(tmp);
            return -1;
        }

        if (n == 0)
        {
            close(fd);
            unlink(tmp);
            return -1;
        }

        offset += (size_t)n;
    }

    if (fsync(fd) != 0)
    {
        close(fd);
        unlink(tmp);
        return -1;
    }

    if (close(fd) != 0)
    {
        unlink(tmp);
        return -1;
    }

    if (rename(tmp, path) != 0)
    {
        unlink(tmp);
        return -1;
    }

    return 0;
}

void to_hex(const unsigned char raw[20], char out[41])
{
    const char hex[] = "0123456789abcdef";
    for (int i = 0; i < 20; i++)
    {
        out[i * 2] = hex[raw[i] >> 4];
        out[i * 2 + 1] = hex[raw[i] & 0x0F];
    }
    out[40] = '\0';
}

static int hex_value(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f')
    {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }
    return -1;
}

int from_hex(const char hex[40], unsigned char raw[20])
{
    for (int i = 0; i < 20; i++)
    {
        int high = hex_value(hex[i * 2]);
        int low = hex_value(hex[i * 2 + 1]);
        if (high < 0 || low < 0)
        {
            return -1;
        }
        raw[i] = (high << 4) | low;
    }
    return 0;
}

unsigned char *read_file(const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL)
    {
        perror(path);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0)
    {
        perror("fseek");
        fclose(fp);
        return NULL;
    }
    long file_size = ftell(fp);
    if (file_size < 0)
    {
        perror("ftell");
        fclose(fp);
        return NULL;
    }
    rewind(fp);

    unsigned char *buffer = malloc(file_size > 0 ? (size_t)file_size : 1);
    if (buffer == NULL)
    {
        perror("malloc");
        fclose(fp);
        return NULL;
    }

    size_t bytes_read = fread(buffer, 1, (size_t)file_size, fp);
    if (bytes_read != (size_t)file_size)
    {
        if (ferror(fp))
            perror("fread");
        else
            fprintf(stderr, "Unexpected end of file: %s\n", path);

        free(buffer);
        fclose(fp);
        return NULL;
    }
    if (fclose(fp) != 0)
    {
        perror("fclose");
        free(buffer);
        return NULL;
    }
    *out_len = bytes_read;
    return buffer;
}

int file_exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0;
}

int mkdir_p(const char *path)
{

    char *copy = strdup(path);
    if (copy == NULL)
    {
        perror("strdup");
        return -1;
    }
    size_t len = strlen(copy);
    while (len > 1 && copy[len - 1] == '/')
    {
        copy[--len] = '\0';
    }
    for (char *p = copy + 1; *p; p++)
    {
        if (*p == '/')
        {
            *p = '\0';
            if (mkdir(copy, 0755) != 0 && errno != EEXIST)
            {
                perror(copy);
                free(copy);
                return -1;
            }
            struct stat st;
            if (stat(copy, &st) != 0 || !S_ISDIR(st.st_mode))
            {
                fprintf(stderr, "%s is not a directory\n", copy);
                free(copy);
                return -1;
            }
            *p = '/';
        }
    }
    if (mkdir(copy, 0755) != 0 && errno != EEXIST)
    {
        perror(copy);
        free(copy);
        return -1;
    }
    struct stat st;
    if (stat(copy, &st) != 0 || !S_ISDIR(st.st_mode))
    {
        fprintf(stderr, "%s is not a directory\n", copy);
        free(copy);
        return -1;
    }
    free(copy);
    return 0;
}