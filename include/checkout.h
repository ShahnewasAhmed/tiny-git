#ifndef CHECKOUT_H
#define CHECKOUT_H

#include "index.h"

int checkout_branch(const char *branch_name);

int check_checkout_safety(const Index *index);
int check_untracked_collisions(
    const Index *current_index,
    const Index *target_index);
int write_checkout_index(const Index *target_index);
int delete_obsolete_files(
    const Index *current_index,
    const Index *target_index);

int update_head(const char *branch_name);

#endif