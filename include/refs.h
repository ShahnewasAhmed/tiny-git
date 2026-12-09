#ifndef REFS_H
#define REFS_H

#include <stddef.h>

int resolve_head(char *branch_path, size_t capacity);
int read_head(char *branch_path, size_t capacity, char commit_hash[41], int *hash_commit);
int update_ref(const char *branch_path, const char commit_hash[41]);
int git_head_commit(char out_hash[41]);
int update_head(const char *branch_name);

#endif