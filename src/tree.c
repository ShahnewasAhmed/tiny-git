#include "tree.h"
#include "utils.h"
#include "object.h"
#include "index.h"
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <limits.h>

void tree_list_free(TreeList *list)
{
    if (list == NULL)
    {
        return;
    }
    for (size_t i = 0; i < list->count; i++)
    {
        free(list->items[i].name);
        if (list->items[i].children != NULL)
        {
            tree_list_free(list->items[i].children);
            free(list->items[i].children);
        }
    }
    free(list->items);
    list->items = NULL;
    list->capacity = 0;
    list->count = 0;
}

int tree_list_has_directory(const TreeList *list, const char *name)
{
    for (size_t i = 0; i < list->count; i++)
    {
        if (list->items[i].children != NULL && strcmp(list->items[i].name, name) == 0)
        {
            return 1;
        }
    }
    return 0;
}

int tree_list_add_file(TreeList *list, const IndexEntry *entry, const char *name)
{
    if (list->count == list->capacity)
    {
        size_t new_capacity = list->capacity == 0 ? 4 : list->capacity * 2;

        TreeItem *new_items = realloc(list->items, sizeof(TreeItem) * new_capacity);
        if (new_items == NULL)
            return -1;
        list->items = new_items;
        list->capacity = new_capacity;
    }

    TreeItem *item = &list->items[list->count];
    item->name = malloc(strlen(name) + 1);
    if (item->name == NULL)
    {
        return -1;
    }
    strcpy(item->name, name);
    strcpy(item->hash, entry->hash);
    strcpy(item->mode, entry->mode);

    item->children = NULL;
    list->count++;
    return 0;
}

int tree_list_add_directory(TreeList *list, const char *name, TreeList *children)
{
    if (list->count == list->capacity)
    {
        size_t new_capacity = list->capacity == 0 ? 4 : list->capacity * 2;

        TreeItem *new_items = realloc(list->items, sizeof(TreeItem) * new_capacity);
        if (new_items == NULL)
            return -1;
        list->items = new_items;
        list->capacity = new_capacity;
    }

    TreeItem *item = &list->items[list->count];
    item->name = malloc(strlen(name) + 1);
    if (item->name == NULL)
    {
        return -1;
    }
    strcpy(item->name, name);
    strcpy(item->mode, "40000");

    item->hash[0] = '\0';
    item->children = children;
    list->count++;
    return 0;
}

int build_tree(Index *index, const char *prefix, TreeList *result)
{
    for (size_t i = 0; i < index->count; i++)
    {
        IndexEntry *entry = &index->entries[i];
        if (strncmp(entry->path, prefix, strlen(prefix)) != 0)
        {
            continue;
        }
        const char *rest = entry->path + strlen(prefix);
        const char *slash = strchr(rest, '/');
        if (slash == NULL)
        {
            if (tree_list_add_file(result, entry, rest) != 0)
            {
                return -1;
            }
            continue;
        }
        size_t dir_len = (size_t)(slash - rest);
        char *dir_name = malloc(dir_len + 1);
        if (dir_name == NULL)
        {
            return -1;
        }
        memcpy(dir_name, rest, dir_len);
        dir_name[dir_len] = '\0';
        if (tree_list_has_directory(result, dir_name))
        {
            free(dir_name);
            continue;
        }

        size_t prefix_len = strlen(prefix);
        char *child_prefix = malloc(prefix_len + dir_len + 2);
        if (child_prefix == NULL)
        {
            free(dir_name);
            return -1;
        }

        snprintf(child_prefix, prefix_len + dir_len + 2, "%s%s/", prefix, dir_name);
        TreeList *children = calloc(1, sizeof(TreeList));
        if (children == NULL)
        {
            free(dir_name);
            free(child_prefix);
            return -1;
        }
        if (build_tree(index, child_prefix, children) != 0)
        {
            free(dir_name);
            free(child_prefix);
            tree_list_free(children);
            free(children);
            return -1;
        }
        if (tree_list_add_directory(result, dir_name, children) != 0)
        {
            free(dir_name);
            free(child_prefix);
            tree_list_free(children);
            free(children);
            return -1;
        }
        free(dir_name);
        free(child_prefix);
    }
    return 0;
}

static int tree_item_compare(const void *a, const void *b)
{
    const TreeItem *left = a;
    const TreeItem *right = b;

    size_t left_len = strlen(left->name);
    size_t right_len = strlen(right->name);

    for (size_t i = 0;; i++)
    {
        unsigned char left_char;
        unsigned char right_char;

        if (i < left_len)
            left_char = (unsigned char)left->name[i];
        else
            left_char = left->children != NULL ? '/' : '\0';

        if (i < right_len)
            right_char = (unsigned char)right->name[i];
        else
            right_char = right->children != NULL ? '/' : '\0';
        if (left_char != right_char)
            return (int)left_char - (int)right_char;
        if (left_char == '\0')
            return 0;
    }
}

void tree_list_sort(TreeList *list)
{
    for (size_t i = 0; i < list->count; i++)
    {
        if (list->items[i].children != NULL)
        {

            tree_list_sort(list->items[i].children);
        }
    }
    qsort(list->items, list->count, sizeof(TreeItem), tree_item_compare);
}

int write_tree_list(TreeList *list, char out_hash[41])
{
    if (list == NULL || out_hash == NULL)
    {
        return -1;
    }

    for (size_t i = 0; i < list->count; i++)
    {
        if (list->items[i].children != NULL)
        {
            char child_hash[41];
            if (write_tree_list(list->items[i].children, child_hash) != 0)
            {
                return -1;
            }
            memcpy(list->items[i].hash, child_hash, sizeof(child_hash));
        }
    }
    size_t total = 0;
    for (size_t i = 0; i < list->count; i++)
    {
        TreeItem *item = &list->items[i];

        size_t mode_len = strlen(item->mode);
        size_t name_len = strlen(item->name);

        size_t entry_size = mode_len + 1 + name_len + 1 + 20;

        if (entry_size > SIZE_MAX - total)
        {
            return -1;
        }
        total += entry_size;
    }

    unsigned char *buffer = malloc(total > 0 ? total : 1);
    if (buffer == NULL)
    {
        return -1;
    }
    size_t offset = 0;
    for (size_t i = 0; i < list->count; i++)
    {
        TreeItem *item = &list->items[i];

        size_t mode_len = strlen(item->mode);
        size_t name_len = strlen(item->name);

        memcpy(buffer + offset, item->mode, mode_len);
        offset += mode_len;
        buffer[offset++] = ' ';

        memcpy(buffer + offset, item->name, name_len);
        offset += name_len;
        buffer[offset++] = '\0';

        unsigned char raw_hash[20];
        if (from_hex(item->hash, raw_hash) != 0)
        {
            free(buffer);
            return -1;
        }
        memcpy(buffer + offset, raw_hash, 20);
        offset += 20;
    }

    int result = write_object("tree", buffer, total, out_hash);
    free(buffer);
    return result;
}

int flatten_tree(const char *tree_hash, const char *prefix, Index *index)
{
    char *type = NULL;
    unsigned char *data = NULL;
    size_t len = 0;

    if (read_object(tree_hash, &type, &data, &len) != 0)
    {
        fprintf(stderr, "Cannot read tree object\n");
        return -1;
    }
    if (type == NULL || strcmp(type, "tree") != 0)
    {
        fprintf(stderr, "Object is not a tree\n");
        free(type);
        free(data);
        return -1;
    }

    size_t prefix_len = strlen(prefix);
    size_t offset = 0;
    while (offset < len)
    {
        unsigned char *space = memchr(data + offset, ' ', len - offset);

        if (space == NULL)
            goto parse_error;
        char mode[7];
        size_t mode_len = (size_t)(space - (data + offset));

        if (mode_len == 0 || mode_len >= sizeof(mode))
            goto parse_error;

        memcpy(mode, data + offset, mode_len);
        mode[mode_len] = '\0';

        unsigned char *name_start = space + 1;

        unsigned char *nul = memchr(name_start, '\0', len - (size_t)(name_start - data));

        if (nul == NULL || nul == name_start)
            goto parse_error;

        size_t name_len = (size_t)(nul - name_start);

        unsigned char *raw_hash = nul + 1;
        size_t hash_offset = (size_t)(raw_hash - data);

        if (len - hash_offset < 20)
            goto parse_error;

        char hex_hash[41];
        to_hex(raw_hash, hex_hash);
        if (prefix_len > SIZE_MAX - name_len - 1)
            goto parse_error;

        char *full_path = malloc(prefix_len + name_len + 1);
        if (full_path == NULL)
            goto memory_error;

        memcpy(full_path, prefix, prefix_len);
        memcpy(full_path + prefix_len, name_start, name_len);

        full_path[prefix_len + name_len] = '\0';

        if (memchr(name_start, '/', name_len) != NULL ||
            (name_len == 1 && name_start[0] == '.') ||
            (name_len == 2 && name_start[0] == '.' &&
             name_start[1] == '.'))
        {
            free(full_path);
            goto parse_error;
        }

        if (strcmp(mode, "40000") == 0)
        {
            size_t path_len = strlen(full_path);
            if (path_len > SIZE_MAX - 2)
            {
                free(full_path);
                goto parse_error;
            }

            char *child_prefix = malloc(path_len + 2);
            if (child_prefix == NULL)
            {
                free(full_path);
                goto memory_error;
            }

            memcpy(child_prefix, full_path, path_len);
            child_prefix[path_len] = '/';
            child_prefix[path_len + 1] = '\0';

            int result = flatten_tree(hex_hash, child_prefix, index);
            free(child_prefix);
            free(full_path);

            if (result != 0)
            {
                free(type);
                free(data);
                return -1;
            }
        }
        else
        {
            if (index_add(index, mode, hex_hash, full_path) != 0)
            {
                free(full_path);
                goto memory_error;
            };
            free(full_path);
        }
        offset = (hash_offset + 20);
    }
    free(type);
    free(data);
    return 0;
parse_error:
    fprintf(stderr, "Malformed tree object\n");
    free(type);
    free(data);
    return -1;

memory_error:
    fprintf(stderr, "Memory allocation or index insertion failed\n");
    free(type);
    free(data);
    return -1;
}