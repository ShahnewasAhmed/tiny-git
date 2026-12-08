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

void free_commit_info(CommitInfo *info)
{
    if (info == NULL)
    {
        return;
    }

    free(info->author);
    free(info->message);
    memset(info, 0, sizeof(*info));
}

int parse_commit(const char *commit_hash, CommitInfo *out)
{
    if (commit_hash == NULL || out == NULL)
        return -1;

    memset(out, 0, sizeof(*out));

    char *type = NULL;
    unsigned char *data = NULL;
    size_t len = 0;

    if (read_object(commit_hash, &type, &data, &len))
    {
        fprintf(stderr, "Failed to read commit object\n");
        return -1;
    }

    if (type == NULL || strcmp("commit", type) != 0)
    {
        fprintf(stderr, "Object is not a commit\n");
        free(type);
        free(data);
        return -1;
    }

    free(type);

    size_t pos = 0;
    size_t message_start = 0;

    int found_author = 0;
    int found_tree = 0;
    int found_message_start = 0;

    while (pos < len)
    {
        size_t line_start = pos;
        while (pos < len && data[pos] != '\n')
            pos++;

        size_t line_len = pos - line_start;

        if (line_len == 0)
        {
            message_start = (pos < len) ? pos + 1 : pos;
            found_message_start = 1;
            break;
        }

        if (line_len >= 5 && memcmp(data + line_start, "tree ", 5) == 0)
        {
            if (found_tree || line_len != 45)
            {
                goto invalid_commit;
            }
            memcpy(out->tree, data + line_start + 5, 40);
            out->tree[40] = '\0';

            unsigned char raw[20];
            if (from_hex(out->tree, raw) != 0)
            {
                goto invalid_commit;
            }
            found_tree = 1;
        }
        else if (line_len >= 7 && memcmp(data + line_start, "parent ", 7) == 0)
        {
            if (out->has_parent || line_len != 47)
            {
                goto invalid_commit;
            }

            memcpy(out->parent, data + line_start + 7, 40);
            out->parent[40] = '\0';

            unsigned char raw[20];
            if (from_hex(out->parent, raw) != 0)
            {
                goto invalid_commit;
            }
            out->has_parent = 1;
        }
        else if (line_len >= 7 && memcmp(data + line_start, "author ", 7) == 0)
        {
            if (found_author)
                goto invalid_commit;
            char *line = malloc(line_len + 1);
            if (line == NULL)
                goto parse_error;
            memcpy(line, data + line_start, line_len);
            line[line_len] = '\0';

            char *timezone = strrchr(line, ' ');
            if (timezone == NULL || strlen(timezone + 1) != 5)
            {
                free(line);
                goto invalid_commit;
            }
            char *timestamp_end = timezone;
            char *timestamp_start = timestamp_end - 1;
            while (timestamp_start > line && *timestamp_start != ' ')
                timestamp_start--;
            if (timestamp_start == line)
            {
                free(line);
                goto invalid_commit;
            }

            char *endptr;
            long timestamp = strtol(timestamp_start + 1, &endptr, 10);

            if (endptr != timestamp_end)
            {
                free(line);
                goto invalid_commit;
            }

            size_t author_len = (size_t)(timestamp_start - line - 7);
            out->author = malloc(author_len + 1);
            if (out->author == NULL)
            {
                free(line);
                goto parse_error;
            }
            memcpy(out->author, line + 7, author_len);
            out->author[author_len] = '\0';

            out->timestamp = (time_t)timestamp;

            memcpy(out->timezone, timezone + 1, 5);
            out->timezone[5] = '\0';
            free(line);
            found_author = 1;
        }
        if (pos < len)
            pos++;
    }
    if (!found_author || !found_tree || !found_message_start)
    {
        goto invalid_commit;
    }

    size_t message_len = len - message_start;
    out->message = malloc(message_len + 1);
    if (out->message == NULL)
    {
        goto parse_error;
    }

    memcpy(out->message, data + message_start, message_len);
    out->message[message_len] = '\0';

    free(data);
    return 0;
invalid_commit:
    fprintf(stderr, "Invalid commit object\n");
parse_error:
    free(data);
    free_commit_info(out);
    return -1;
}

int print_commit_history(const char *commit_hash)
{
    CommitInfo info;
    if (parse_commit(commit_hash, &info) != 0)
    {
        return -1;
    }

    printf("commit %s\n", commit_hash);
    printf("Author: %s\n", info.author);

    struct tm *tm_info = gmtime(&info.timestamp);

    if (tm_info != NULL)
    {
        char date[64];
        strftime(date, sizeof(date), "%Y-%m-%d %H:%M:%S UTC", tm_info);
        printf("Date:   %s\n", date);
    }

    printf("\n    %s", info.message);

    if (info.message[0] == '\0' ||
        info.message[strlen(info.message) - 1] != '\n')
    {
        printf("\n");
    }

    char parent_hash[41];
    int has_parent = info.has_parent;

    if (has_parent)
        memcpy(parent_hash, info.parent, sizeof(parent_hash));

    free_commit_info(&info);
    if (!has_parent)
    {
        return 0;
    }
    return print_commit_history(parent_hash);
}