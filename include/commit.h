#ifndef COMMIT_H
#define COMMIT_H

int read_commit_tree(const char *commit_hash, char tree_hash[41]);
int is_tree_unchanged(const char *parent_hash, const char *new_tree_hash);
int build_commit_content(const char *tree_hash, const char *parent_hash, const char *message, char **out_content, size_t *out_len);
int create_commit_object(const char *tree_hash, const char *parent_hash, const char *message, char commit_hash[41]);

#endif