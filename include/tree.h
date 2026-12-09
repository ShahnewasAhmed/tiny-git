#ifndef TREE_H
#define TREE_H

#include <stddef.h>
#include "index.h"

typedef struct TreeList TreeList;

typedef struct
{
    char *name;
    char mode[7];
    char hash[41];
    TreeList *children;
} TreeItem;

struct TreeList
{
    TreeItem *items;
    size_t count;
    size_t capacity;
};

int flatten_tree(const char *tree_hash, const char *prefix, Index *index);
void tree_list_free(TreeList *list);
void tree_list_sort(TreeList *list);
int write_tree_list(TreeList *list, char out_hash[41]);
int build_tree(Index *index, const char *prefix, TreeList *result);

#endif