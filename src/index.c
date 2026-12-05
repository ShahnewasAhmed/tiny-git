#include "index.h"
#include <stdlib.h>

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