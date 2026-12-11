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
int index_add(Index *index, const char *mode, const char *hash, const char *path);
int stage_file(Index *index, const char *path);
int stage_path(Index *index, const char *path);
int get_file_mode(const char *path, char mode[7]);
int index_remove(Index *index, const char *path);

#endif
