#include "index.h"
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#define _POSIX_C_SOURCE 200809L

#include <sys/types.h>
#include "utils.h"

#define INDEX_PATH ".mygit/index"

void index_init(Index *index)
{
    index->entries = NULL;
    index->count = 0;
    index->capacity = 0;
}

void index_free(Index *index)
{
    for (size_t i = 0; i < index->count; i++)
    {
        free(index->entries[i].path);
    }
    free(index->entries);

    index->entries = NULL;
    index->count = 0;
    index->capacity = 0;
}

static int index_reserve(Index *index, size_t needed)
{
    if (needed <= index->capacity)
    {
        return 0;
    }
    size_t new_capacity = index->capacity ? index->capacity * 2 : 8;
    while (new_capacity < needed)
    {
        new_capacity *= 2;
    }
    IndexEntry *new_entries = realloc(index->entries, new_capacity * sizeof(IndexEntry));
    if (!new_entries)
        return -1;
    index->entries = new_entries;
    index->capacity = new_capacity;
    return 0;
}

int index_load(Index *index)
{
    index_free(index);
    index_init(index);

    FILE *fp = fopen(INDEX_PATH, "r");
    if (!fp)
    {
        if (errno == ENOENT)
        {
            return 0;
        }
        return -1;
    }

    char *line = NULL;
    size_t line_capacity = 0;
    ssize_t length;
    while ((length = getline(&line, &line_capacity, fp)) != -1)
    {
        if (length > 0 && line[length - 1] == '\n')
        {
            line[--length] = '\0';
        }
        if (length == 0)
        {
            fprintf(stderr, "Invalid index: empty line\n");
            goto error;
        }

        if (length < 49 ||
            line[6] != ' ' ||
            line[47] != ' ' ||
            line[48] == '\0')
        {
            fprintf(stderr, "Invalid index entry\n");
            goto error;
        }
        if (strncmp(line, "100644", 6) != 0 && strncmp(line, "100755", 6) != 0)
        {
            fprintf(stderr, "Invalid file mode\n");
            goto error;
        }
        for (int i = 7; i < 47; i++)
        {
            if (!isxdigit((unsigned char)line[i]))
            {
                fprintf(stderr, "Invalid object hash\n");
                goto error;
            }
        }
        if (index_reserve(index, index->count + 1) != 0)
        {
            goto error;
        }

        IndexEntry *entry = &index->entries[index->count];
        memcpy(entry->mode, line, 6);
        entry->mode[6] = '\0';
        memcpy(entry->hash, line + 7, 40);
        entry->hash[40] = '\0';
        entry->path = strdup(line + 48);

        if (!entry->path)
        {
            goto error;
        }
        index->count++;
    }
    if (ferror(fp))
        goto error;

    free(line);
    fclose(fp);

    return 0;
error:
    free(line);
    fclose(fp);
    index_free(index);
    return -1;
}

static int compare_entries(const void *a, const void *b)
{
    const IndexEntry *entry_a = a;
    const IndexEntry *entry_b = b;
    return strcmp(entry_a->path, entry_b->path);
}

int index_save(Index *index)
{
    qsort(index->entries, index->count, sizeof(IndexEntry), compare_entries);
    size_t total = 0;
    for (size_t i = 0; i < index->count; i++)
    {
        size_t path_len = strlen(index->entries[i].path);
        if (total > SIZE_MAX - 50 ||
            path_len > SIZE_MAX - total - 50)
        {
            return -1;
        }

        total += 49 + path_len;
    }
    char *buffer = malloc(total + 1);
    if (!buffer)
    {
        return -1;
    }
    size_t offset = 0;
    for (size_t i = 0; i < index->count; i++)
    {
        IndexEntry *entry = &index->entries[i];
        size_t path_len = strlen(index->entries[i].path);

        memcpy(buffer + offset, entry->mode, 6);
        offset += 6;
        buffer[offset++] = ' ';

        memcpy(buffer + offset, entry->hash, 40);
        offset += 40;
        buffer[offset++] = ' ';

        memcpy(buffer + offset, entry->path, path_len);
        offset += path_len;

        buffer[offset++] = '\n';
    }
    buffer[offset] = '\0';
    int result = write_atomic(INDEX_PATH, buffer, offset);
    free(buffer);
    return result;
}