#ifndef INDEX_H
#define INDEX_H
#include <stddef.h>

typedef struct
{
    char mode[7];
    char hash[41];
    char *path;
} IndexEntry;

typedef struct
{
    IndexEntry *entries;
    size_t count;
    size_t capacity;
} Index;

void index_init(Index *index);
void index_free(Index *index);
int index_load(Index *index);
int index_save(Index *index);

#endif