#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>

#include "commit.h"
#include "object.h"
#include "utils.h"

int create_commit_object(const char *tree_hash, const char *parent_hash, const char *message, char commit_hash[41])
{
    char *content = NULL;
    size_t content_len = 0;

    if (build_commit_content(tree_hash, parent_hash, message, &content, &content_len) != 0)
    {
        return -1;
    }

    int result = (write_object("commit", content, content_len, commit_hash));
    free(content);
    if (result != 0)
    {
        fprintf(stderr, "Failed to write commit object\n");
        return -1;
    }
    return 0;
}

int build_commit_content(const char *tree_hash, const char *parent_hash, const char *message, char **out_content, size_t *out_len)
{
    const char *name = getenv("MYGIT_NAME");
    const char *email = getenv("MYGIT_EMAIL");

    if (name == NULL || name[0] == '\0')
    {
        name = "Shahnewas Ahmed";
    }
    if (email == NULL || email[0] == '\0')
    {
        email = "shahnewas2005@gmail.com";
    }

    time_t timestamp = time(NULL);

    int needed = 0;
    if (parent_hash != NULL)
    {
        needed = snprintf(NULL, 0, "tree %s\n"
                                   "parent %s\n"
                                   "author %s <%s> %ld +0000\n"
                                   "committer %s <%s> %ld +0000\n"
                                   "\n"
                                   "%s\n",
                          tree_hash, parent_hash,
                          name, email, (long)timestamp,
                          name, email, (long)timestamp,
                          message);
    }
    else
    {
        needed = snprintf(NULL, 0, "tree %s\n"
                                   "author %s <%s> %ld +0000\n"
                                   "committer %s <%s> %ld +0000\n"
                                   "\n"
                                   "%s\n",
                          tree_hash,
                          name, email, (long)timestamp,
                          name, email, (long)timestamp,
                          message);
    }

    if (needed < 0)
    {
        return -1;
    }

    char *content = malloc((size_t)needed + 1);
    if (content == NULL)
        return -1;

    if (parent_hash != NULL)
    {
        needed = snprintf(content, (size_t)needed + 1, "tree %s\n"
                                                       "parent %s\n"
                                                       "author %s <%s> %ld +0000\n"
                                                       "committer %s <%s> %ld +0000\n"
                                                       "\n"
                                                       "%s\n",
                          tree_hash, parent_hash,
                          name, email, (long)timestamp,
                          name, email, (long)timestamp,
                          message);
    }
    else
    {
        needed = snprintf(content, (size_t)needed + 1, "tree %s\n"
                                                       "author %s <%s> %ld +0000\n"
                                                       "committer %s <%s> %ld +0000\n"
                                                       "\n"
                                                       "%s\n",
                          tree_hash,
                          name, email, (long)timestamp,
                          name, email, (long)timestamp,
                          message);
    }

    *out_content = content;
    *out_len = (size_t)needed;
    return 0;
}

int is_tree_unchanged(const char *parent_hash, const char *new_tree_hash)
{
    char old_tree_hash[41];
    if (read_commit_tree(parent_hash, old_tree_hash) != 0)
    {
        return -1;
    }
    return strcmp(old_tree_hash, new_tree_hash) == 0;
}

int read_commit_tree(const char *commit_hash, char tree_hash[41])
{
    size_t len = 0;
    unsigned char *data = NULL;
    char *type = NULL;
    tree_hash[0] = '\0';

    if (read_object(commit_hash, &type, &data, &len) != 0)
    {
        fprintf(stderr, "Failed to read commit object\n");
        free(type);
        free(data);
        return -1;
    }

    if (type == NULL || strcmp(type, "commit") != 0)
    {
        fprintf(stderr, "Object is not a commit\n");
        free(type);
        free(data);
        return -1;
    }

    size_t pos = 0;
    while (pos < len)
    {
        size_t line_start = pos;
        while (pos < len && data[pos] != '\n')
        {
            pos++;
        }

        size_t line_len = pos - line_start;
        if (line_len >= 5 && memcmp("tree ", data + line_start, 5) == 0)
        {
            if (line_len != 45)
            {
                fprintf(stderr, "Invalid tree hash length\n");
                free(type);
                free(data);
                return -1;
            }

            memcpy(tree_hash, data + line_start + 5, 40);
            tree_hash[40] = '\0';
            unsigned char raw[20];
            if (from_hex(tree_hash, raw) != 0)
            {
                fprintf(stderr, "Invalid tree hash\n");
                tree_hash[0] = '\0';
                free(type);
                free(data);
                return -1;
            }
            free(type);
            free(data);
            return 0;
        }
        if (pos < len)
            pos++;
    }
    fprintf(stderr, "Commit object has no tree entry\n");

    free(type);
    free(data);
    return -1;
}