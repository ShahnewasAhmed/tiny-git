#ifndef BRANCH_H
#define BRANCH_H

int create_branch(const char *name);
int list_branch(void);
int resolve_branch(const char *name, char out_hash[41]);
int valid_branch_name(const char *name);
#endif