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