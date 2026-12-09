#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdlib.h>
#include <limits.h>

#include "refs.h"
#include "utils.h"
#include "branch.h"

#define HEAD_PATH ".tiny-git/HEAD"

int git_head_commit(char out_hash[41])
{
    char branch_path[256];
    if (resolve_head(branch_path, sizeof(branch_path)) != 0)
    {
        return -1;
    }

    size_t len;
    unsigned char *data = read_file(branch_path, &len);

    if (data == NULL)
    {
        perror("branch reference");
        return -1;
    }

    while (len > 0 && (data[len - 1] == '\n' || data[len - 1] == '\r'))
    {
        len--;
    }

    if (len != 40)
    {
        fprintf(stderr, "Invalid commit hash\n");
        free(data);
        return -1;
    }

    memcpy(out_hash, data, 40);
    out_hash[40] = '\0';

    free(data);
    return 0;
}

int resolve_head(char *branch_path, size_t capacity)
{
    size_t len;
    unsigned char *data = read_file(".tiny-git/HEAD", &len);
    if (data == NULL)
    {
        perror("HEAD");
        return -1;
    }

    while (len > 0 && (data[len - 1] == '\n' || data[len - 1] == '\r'))
    {
        len--;
    }

    const char prefix[] = "ref: ";
    size_t prefix_len = sizeof(prefix) - 1;

    if (len <= prefix_len || memcmp(data, prefix, prefix_len) != 0)
    {
        fprintf(stderr, "Invalid HEAD\n");
        free(data);
        return -1;
    }
    size_t ref_len = len - prefix_len;

    const char branch_prefix[] = "refs/heads/";

    if (ref_len <= sizeof(branch_prefix) - 1 || memcmp(data + prefix_len, branch_prefix, sizeof(branch_prefix) - 1) != 0)
    {
        fprintf(stderr, "Unsupported HEAD reference\n");
        free(data);
        return -1;
    }

    if (memchr(data + prefix_len, '.', ref_len) != NULL)
    {
        for (size_t i = prefix_len; i < len; i++)
        {
            if (data[i] == '.' && i < len - 1 && data[i + 1] == '.')
            {
                fprintf(stderr, "Invalid branch path\n");
                free(data);
                return -1;
            }
        }
    }

    int written = snprintf(branch_path, capacity, ".tiny-git/%.*s", (int)ref_len, data + prefix_len);

    free(data);
    if (written < 0 || (size_t)written >= capacity)
    {
        fprintf(stderr, "Branch path too long\n");
        return -1;
    }
    return 0;
}

int read_head(char *branch_path, size_t capacity, char commit_hash[41], int *has_commit)
{
    if (resolve_head(branch_path, capacity) != 0)
    {
        return -1;
    }
    *has_commit = 0;
    commit_hash[0] = '\0';

    if (!file_exists(branch_path))
    {
        return 0;
    }

    size_t len;
    unsigned char *data = read_file(branch_path, &len);

    if (data == NULL)
    {
        perror("branch reference");
        return -1;
    }

    while (len > 0 && (data[len - 1] == '\n' || data[len - 1] == '\r'))
    {
        len--;
    }

    unsigned char raw[20];
    if (len != 40 || from_hex((const char *)data, raw) != 0)
    {
        fprintf(stderr, "Invalid branch reference\n");
        free(data);
        return -1;
    }
    memcpy(commit_hash, data, 40);
    commit_hash[40] = '\0';
    free(data);
    *has_commit = 1;
    return 0;
}

int update_ref(const char *branch_path, const char commit_hash[41])
{
    unsigned char raw[20];
    if (strlen(commit_hash) != 40 || from_hex(commit_hash, raw) != 0)
    {
        fprintf(stderr, "Invalid commit hash\n");
        return -1;
    }

    char content[42];

    snprintf(content, sizeof(content), "%s\n", commit_hash);

    if (write_atomic(branch_path, content, strlen(content)) != 0)
    {
        perror("Updating branch reference");
        return -1;
    }
    return 0;
}

int update_head(const char *branch_name)
{
    if (branch_name == NULL || !valid_branch_name(branch_name))
    {
        fprintf(stderr, "Checkout: invalid branch name\n");
        return -1;
    }

    char buffer[PATH_MAX];

    int len = snprintf(buffer, sizeof(buffer), "ref: refs/heads/%s\n", branch_name);
    if (len < 0 || (size_t)len >= sizeof(buffer))
    {
        fprintf(stderr, "Checkout: HEAD path too long\n");
        return -1;
    }

    if (write_atomic(HEAD_PATH, buffer, (size_t)len) != 0)
    {
        perror("Checkout: failed to update HEAD");
        return -1;
    }
    return 0;
}