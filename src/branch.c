#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
#include <ctype.h>
#include <errno.h>
#include "utils.h"
#include "object.h"
#include <dirent.h>

#define GIT_DIR ".tiny-git"
#define HEAD_FILE ".tiny-git/HEAD"
#define BRANCH_DIR ".tiny-git/refs/heads"

int valid_branch_name(const char *name)
{
    if (!name || !*name)
        return 0;

    if (name[0] == '-' || name[0] == '.')
        return 0;

    size_t len = strlen(name);

    if (name[len - 1] == '.' || strstr(name, ".."))
        return 0;

    if (len >= 5 && strcmp(name + len - 5, ".lock") == 0)
        return 0;

    for (size_t i = 0; i < len; i++)
    {
        unsigned char c = (unsigned char)name[i];

        if (!isalnum(c) && c != '_' && c != '-')
            return 0;
    }

    return 1;
}

static int read_line(const char *path, char *buf, size_t size)
{
    FILE *fp = fopen(path, "r");

    if (!fp)
        return -1;

    if (!fgets(buf, size, fp))
    {
        fclose(fp);
        return -1;
    }

    if (!strchr(buf, '\n') && !feof(fp))
    {
        fclose(fp);
        return -1;
    }

    fclose(fp);

    buf[strcspn(buf, "\r\n")] = '\0';
    return 0;
}

static int valid_hash(const char *hash)
{
    if (strlen(hash) != 40)
        return 0;

    for (int i = 0; i < 40; i++)
    {
        if (!isxdigit((unsigned char)hash[i]))
            return 0;
    }

    return 1;
}

int list_branch(void)
{
    char head[256];
    char current_branch[256] = "";

    if (read_line(HEAD_FILE, head, sizeof(head)) != 0)
    {
        perror("Cannot read HEAD");
        return -1;
    }

    if (strncmp(head, "ref: refs/heads/", 16) == 0)
    {
        snprintf(current_branch, sizeof(current_branch), "%s", head + 16);
    }

    DIR *dir = opendir(BRANCH_DIR);
    if (dir == NULL)
    {
        perror("Cannot open branches directory");
        return -1;
    }

    struct dirent *entry;
    struct stat st;
    char path[PATH_MAX];

    while ((entry = readdir(dir)) != NULL)
    {
        if (strcmp(entry->d_name, ".") == 0 ||
            strcmp(entry->d_name, "..") == 0)
        {
            continue;
        }

        snprintf(path, sizeof(path), "%s/%s", BRANCH_DIR, entry->d_name);
        if (lstat(path, &st) != 0 || !S_ISREG(st.st_mode))
            continue;
        if (strcmp(current_branch, entry->d_name) == 0)
        {
            printf("* %s\n", entry->d_name);
        }
        else
            printf("  %s\n", entry->d_name);
    }
    closedir(dir);
    return 0;
}

int create_branch(const char *name)
{
    char head[256];
    char current_ref[256];
    char current_hash[64];

    char new_branch_path[PATH_MAX];
    char current_branch_path[PATH_MAX];

    if (!valid_branch_name(name))
    {
        fprintf(stderr, "Invalid branch name: %s\n", name);
        return -1;
    }

    if (read_line(HEAD_FILE, head, sizeof(head)) != 0)
    {
        perror("Cannot read HEAD");
        return -1;
    }

    if (strncmp(head, "ref: ", 5) != 0)
    {
        fprintf(stderr, "Cannot create branch from detached HEAD\n");
        return -1;
    }

    const char *ref = head + 5;

    if (strncmp(ref, "refs/heads/", 11) != 0 ||
        !valid_branch_name(ref + 11))
    {
        fprintf(stderr, "Invalid HEAD reference\n");
        return -1;
    }

    snprintf(current_ref, sizeof(current_ref), "%s", ref);

    snprintf(current_branch_path, sizeof(current_branch_path), "%s/%s", GIT_DIR, current_ref);

    if (read_line(current_branch_path, current_hash, sizeof(current_hash)) != 0)
    {
        fprintf(stderr, "Current branch has no commit yet\n");
        return -1;
    }
    if (!valid_hash(current_hash))
    {
        fprintf(stderr, "Invalid commit hash in current branch\n");
        return -1;
    }

    snprintf(new_branch_path, sizeof(new_branch_path), "%s/%s", BRANCH_DIR, name);
    struct stat st;

    if (lstat(new_branch_path, &st) == 0)
    {
        fprintf(stderr, "Branch '%s' already exists\n", name);
        return -1;
    }

    if (errno != ENOENT)
    {
        perror("Cannot check branch path");
        return -1;
    }

    if (!valid_hash(current_hash))
    {
        fprintf(stderr, "Branch: invalid commit hash\n");
        return -1;
    }

    char branch_content[42];
    memcpy(branch_content, current_hash, 40);
    branch_content[40] = '\n';
    branch_content[41] = '\0';

    if (write_atomic(new_branch_path, branch_content, strlen(branch_content)) != 0)
    {
        perror("Cannot create branch");
        return -1;
    }

    printf("Created branch '%s'\n", name);
    return 0;
}

int resolve_branch(const char *name, char out_hash[41])
{
    if (!valid_branch_name(name))
    {
        fprintf(stderr, "Invalid branch name: %s\n", name);
        return -1;
    }
    char branch_path[PATH_MAX];
    char hash[42];

    int len = snprintf(branch_path, sizeof(branch_path), "%s/%s", BRANCH_DIR, name);
    if (len < 0 || (size_t)len >= sizeof(branch_path))
    {
        fprintf(stderr, "Branch path too long\n");
        return -1;
    }

    if (read_line(branch_path, hash, sizeof(hash)) != 0)
    {
        fprintf(stderr, "Branch '%s' does not exist\n", name);
        return -1;
    }

    if (!valid_hash(hash))
    {
        fprintf(stderr, "Invalid commit hash in branch '%s'\n", name);
        return -1;
    }

    strcpy(out_hash, hash);
    return 0;
}

int get_commit_tree(const char *commit_hash, char tree_hash[41])
{
    char *type = NULL;
    unsigned char *data = NULL;
    size_t len = 0;

    if (read_object(commit_hash, &type, &data, &len) != 0)
    {
        fprintf(stderr, "Cannot read commit object\n");
        return -1;
    }
    if (strcmp(type, "commit") != 0)
    {
        fprintf(stderr, "Object is not a commit\n");
        free(type);
        free(data);
        return -1;
    }

    char *line = (char *)data;
    char *end = (char *)data + len;

    while (line < end)
    {
        char *newline = memchr(line, '\n', end - line);

        size_t line_len = newline ? (size_t)(newline - line) : (size_t)(end - line);

        if (line_len == 45 && strncmp(line, "tree ", 5) == 0)
        {
            memcpy(tree_hash, line + 5, 40);
            tree_hash[40] = '\0';

            if (!valid_hash(tree_hash))
            {
                fprintf(stderr, "Invalid tree hash in commit\n");
                free(type);
                free(data);
                return -1;
            }

            free(type);
            free(data);
            return 0;
        }

        if (!newline)
            break;
        line = newline + 1;
        if (line_len == 0)
        {
            break;
        }
    }
    fprintf(stderr, "Commit object has no tree entry\n");
    free(type);
    free(data);
    return -1;
}