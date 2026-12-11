#include <stdio.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

#include "index.h"
#include "refs.h"
#include "commit.h"
#include "tree.h"
#include "status.h"
#include "utils.h"
#include "index.h"
#include "checkout.h"
#include "object.h"

int build_head_map(Index *head_map)
{
    index_init(head_map);
    char branch_path[PATH_MAX];
    char commit_hash[41];
    int has_commit;

    if (read_head(branch_path, sizeof(branch_path), commit_hash, &has_commit) != 0)
    {
        index_free(head_map);
        return -1;
    }

    if (!has_commit)
        return 0;

    char tree_hash[41];

    if (read_commit_tree(commit_hash, tree_hash) != 0)
    {
        index_free(head_map);
        return -1;
    }

    if (flatten_tree(tree_hash, "", head_map) != 0)
    {
        index_free(head_map);
        return -1;
    }
    return 0;
}

int build_index_map(Index *index_map)
{
    index_init(index_map);

    if (index_load(index_map) != 0)
    {
        index_free(index_map);
        return -1;
    }
    return 0;
}

static const IndexEntry *find_entry(const Index *index, const char *path)
{
    for (size_t i = 0; i < index->count; i++)
    {
        if (strcmp(index->entries[i].path, path) == 0)
        {
            return &index->entries[i];
        }
    }
    return NULL;
}

void print_staged_changes(Index *head_map, Index *index_map)
{

    printf("Changes to be committed:\n");
    for (size_t i = 0; i < head_map->count; i++)
    {
        const IndexEntry *head_entry = &head_map->entries[i];

        const IndexEntry *index_entry =
            find_entry(index_map, head_entry->path);

        if (index_entry == NULL)
        {
            printf("    deleted:   %s\n", head_entry->path);
        }
        else if (strcmp(head_entry->hash, index_entry->hash) != 0)
        {
            printf("    modified:  %s\n", head_entry->path);
        }
    }

    for (size_t i = 0; i < index_map->count; i++)
    {
        const IndexEntry *index_entry = &index_map->entries[i];

        const IndexEntry *head_entry =
            find_entry(head_map, index_entry->path);

        if (head_entry == NULL)
        {
            printf("    new file:  %s\n", index_entry->path);
        }
    }
}

static int hash_working_file(const char *path, char hash[41])
{
    size_t len;
    unsigned char *data = read_file(path, &len);

    if (data == NULL)
        return -1;

    int result = hash_object("blob", data, len, hash);
    free(data);
    return result;
}

static int scan_working_directory(Index *working_map, const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0)
        return -1;
    if (S_ISREG(st.st_mode))
    {
        char hash[41];
        char mode[7];

        if (hash_working_file(path, hash) != 0)
        {
            return -1;
        }
        if (get_file_mode(path, mode) != 0)
            return -1;
        const char *relative_path = (strncmp(path, "./", 2) == 0) ? path + 2 : path;

        if (index_add(working_map, mode, hash, relative_path) != 0)
            return -1;
        return 0;
    }
    if (S_ISDIR(st.st_mode))
    {
        DIR *dir = opendir(path);
        if (dir == NULL)
            return -1;
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL)
        {
            if (strcmp(entry->d_name, ".") == 0 ||
                strcmp(entry->d_name, "..") == 0 ||
                strcmp(entry->d_name, ".tiny-git") == 0 ||
                strcmp(entry->d_name, ".git") == 0)
                continue;
            char child[PATH_MAX];

            int written = snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
            if (written < 0 || (size_t)written >= sizeof(child))
            {
                closedir(dir);
                return -1;
            }
            if (scan_working_directory(working_map, child) != 0)
            {
                closedir(dir);
                return -1;
            }
        }
        closedir(dir);
        return 0;
    }
    return -1;
}

int build_working_map(Index *working_map)
{
    index_init(working_map);
    if (scan_working_directory(working_map, ".") != 0)
    {
        index_free(working_map);
        return -1;
    }
    return 0;
}

void print_unstaged_changes(Index *working_map, Index *index_map)
{
    printf("\nChanges not staged for commit:\n");
    for (size_t i = 0; i < index_map->count; i++)
    {
        const IndexEntry *index_entry = &index_map->entries[i];

        const IndexEntry *working_entry = find_entry(working_map, index_entry->path);

        if (working_entry == NULL)
        {
            printf("    deleted:   %s\n", index_entry->path);
        }

        else if (strcmp(working_entry->hash, index_entry->hash) != 0)
        {
            printf("    modified:  %s\n", index_entry->path);
        }
    }
}

void print_untracked_files(Index *working_map, Index *index_map)
{
    printf("\nUntracked files:\n");
    for (size_t i = 0; i < working_map->count; i++)
    {
        const IndexEntry *working_entry = &working_map->entries[i];

        const IndexEntry *index_entry = find_entry(index_map, working_entry->path);

        if (index_entry == NULL)
        {
            printf("    %s\n", working_entry->path);
        }
    }
}

int cmd_status(void)
{
    Index head_map, index_map, working_map;

    index_init(&head_map);
    index_init(&index_map);
    index_init(&working_map);

    if (build_head_map(&head_map) != 0)
        goto cleanup;

    if (build_index_map(&index_map) != 0)
        goto cleanup;

    if (build_working_map(&working_map) != 0)
        goto cleanup;

    print_staged_changes(&head_map, &index_map);
    print_unstaged_changes(&working_map, &index_map);
    print_untracked_files(&working_map, &index_map);

    index_free(&head_map);
    index_free(&index_map);
    index_free(&working_map);

    return 0;

cleanup:
    index_free(&head_map);
    index_free(&index_map);
    index_free(&working_map);

    fprintf(stderr, "tiny-git: failed to read repository status\n");
    return -1;
}