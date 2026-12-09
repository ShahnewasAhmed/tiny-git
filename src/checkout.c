#include "branch.h"
#include "commit.h"
#include "index.h"
#include "object.h"
#include "refs.h"
#include "tree.h"
#include "utils.h"
#include "checkout.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

int checkout_branch(const char *branch_name)
{
    Index current_index;
    Index target_index;

    index_init(&current_index);
    index_init(&target_index);

    char commit_hash[41];
    char tree_hash[41];

    if (resolve_branch(branch_name, commit_hash) != 0)
        goto cleanup;
    if (read_commit_tree(commit_hash, tree_hash) != 0)
        goto cleanup;
    if (index_load(&current_index) != 0)
        goto cleanup;
    if (check_checkout_safety(&current_index) != 0)
        goto cleanup;
    if (flatten_tree(tree_hash, "", &target_index) != 0)
        goto cleanup;
    if (check_untracked_collisions(&current_index, &target_index) != 0)
        goto cleanup;
    if (write_checkout_index(&target_index) != 0)
        goto cleanup;
    if (delete_obsolete_files(&current_index, &target_index) != 0)
        goto cleanup;
    if (index_save(&target_index) != 0)
        goto cleanup;
    if (update_head(branch_name) != 0)
        goto cleanup;

    index_free(&current_index);
    index_free(&target_index);
    return 0;
cleanup:
    index_free(&current_index);
    index_free(&target_index);
    return -1;
}

int check_checkout_safety(const Index *index)
{
    if (index == NULL)
        return -1;

    for (size_t i = 0; i < index->count; i++)
    {
        const IndexEntry *entry = &index->entries[i];

        size_t len;
        unsigned char *data = read_file(entry->path, &len);

        if (data == NULL)
        {
            fprintf(stderr,
                    "Checkout blocked: cannot read tracked file '%s'\n",
                    entry->path);
            return -1;
        }

        char working_hash[41];
        char working_mode[7];

        int hash_result = hash_object("blob", data, len, working_hash);
        int mode_result = get_file_mode(entry->path, working_mode);

        free(data);
        if (hash_result != 0 || mode_result != 0)
        {

            fprintf(stderr,
                    "Checkout blocked: cannot verify '%s'\n",
                    entry->path);
            return -1;
        }
        if (strcmp(working_hash, entry->hash) != 0 || strcmp(working_mode, entry->mode) != 0)
        {
            fprintf(stderr,
                    "Checkout blocked: local changes in '%s'\n",
                    entry->path);
            return -1;
        }
    }
    return 0;
}

int index_contains_path(const char *path, const Index *index)
{
    if (path == NULL || index == NULL)
        return 0;

    for (size_t i = 0; i < index->count; i++)
    {
        if (strcmp(path, index->entries[i].path) == 0)
            return 1;
    }
    return 0;
}

int check_untracked_collisions(const Index *current_index, const Index *target_index)
{
    if (current_index == NULL || target_index == NULL)
        return -1;

    for (size_t i = 0; i < target_index->count; i++)
    {
        const IndexEntry *entry = &target_index->entries[i];
        if (index_contains_path(entry->path, current_index))
            continue;

        struct stat st;

        if (lstat(entry->path, &st) == 0)
        {
            fprintf(stderr,
                    "Checkout blocked: untracked file would be overwritten: '%s'\n",
                    entry->path);
            return -1;
        }
        if (errno != ENOENT)
        {
            perror("Checkout: cannot inspect path");
            return -1;
        }
    }
    return 0;
}

int write_checkout_index(const Index *target_index)
{
    if (target_index == NULL)
        return -1;

    for (size_t i = 0; i < target_index->count; i++)
    {
        const IndexEntry *entry = &target_index->entries[i];

        char *type = NULL;
        unsigned char *data = NULL;
        size_t len = 0;

        if (read_object(entry->hash, &type, &data, &len) != 0)
        {
            fprintf(stderr, "Checkout: cannot read object for '%s'\n",
                    entry->path);
            return -1;
        }

        if (strcmp("blob", type) != 0)
        {
            fprintf(stderr, "Checkout: expected blob for '%s'\n",
                    entry->path);
            free(type);
            free(data);
            return -1;
        }

        free(type);
        char *path_copy = strdup(entry->path);
        if (path_copy == NULL)
        {
            perror("strdup");
            free(data);
            return -1;
        }

        char *last_slash = strrchr(path_copy, '/');
        if (last_slash != NULL)
        {
            *last_slash = '\0';
            if (mkdir_p(path_copy) != 0)
            {
                fprintf(stderr, "Checkout: cannot create directory for '%s'\n",
                        entry->path);
                free(path_copy);
                free(data);
                return -1;
            }
        }

        free(path_copy);
        if (write_atomic(entry->path, data, len) != 0)
        {
            fprintf(stderr, "Checkout: cannot write '%s'\n", entry->path);
            free(data);
            return -1;
        }

        free(data);
        mode_t permission;

        if (strcmp(entry->mode, "100644") == 0)
        {
            permission = 0644;
        }
        else if (strcmp(entry->mode, "100755") == 0)
        {
            permission = 0755;
        }
        else
        {
            fprintf(stderr, "Checkout: unsupported file mode '%s'\n",
                    entry->mode);
            return -1;
        }

        if (chmod(entry->path, permission) != 0)
        {
            perror(entry->path);
            return -1;
        }
    }

    return 0;
}

int remove_empty_parent_dirs(const char *path)
{
    if (path == NULL)
        return -1;

    char *path_copy = strdup(path);
    if (path_copy == NULL)
    {
        perror("strdup");
        return -1;
    }

    char *last_slash = strrchr(path_copy, '/');
    while (last_slash != NULL)
    {
        *last_slash = '\0';
        if (path_copy[0] == '\0')
            break;
        if (rmdir(path_copy) != 0)
        {
            if (errno == ENOTEMPTY || errno == EEXIST)
                break;
            if (errno == ENOENT)
                break;
            perror(path_copy);
            free(path_copy);
            return -1;
        }
        last_slash = strrchr(path_copy, '/');
    }
    free(path_copy);
    return 0;
}

int delete_obsolete_files(const Index *current_index, const Index *target_index)
{
    if (current_index == NULL || target_index == NULL)
    {
        return -1;
    }

    for (size_t i = 0; i < current_index->count; i++)
    {
        const IndexEntry *entry = &current_index->entries[i];

        if (index_contains_path(entry->path, target_index))
            continue;

        if (unlink(entry->path) != 0)
        {
            if (errno == ENOENT)
                continue;

            perror(entry->path);
            return -1;
        }

        if (remove_empty_parent_dirs(entry->path) != 0)
        {
            return -1;
        }
    }
    return 0;
}