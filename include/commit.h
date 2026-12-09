#ifndef COMMIT_H
#define COMMIT_H

#include <time.h>
typedef struct
{
    char tree[41];
    char parent[41];
    ;
    int has_parent;

    char *author;
    time_t timestamp;
    char timezone[6];

    char *message;
} CommitInfo;

int read_commit_tree(const char *commit_hash, char tree_hash[41]);
int is_tree_unchanged(const char *parent_hash, const char *new_tree_hash);
int build_commit_content(const char *tree_hash, const char *parent_hash, const char *message, char **out_content, size_t *out_len);
int create_commit_object(const char *tree_hash, const char *parent_hash, const char *message, char commit_hash[41]);

int parse_commit(const char *commit_hash, CommitInfo *out);
int print_commit_history(const char *commit_hash);
void free_commit(CommitInfo *info);

#endif