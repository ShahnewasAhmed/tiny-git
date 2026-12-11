#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>

#include "utils.h"
#include "object.h"
#include "index.h"
#include "tree.h"
#include "commit.h"
#include "checkout.h"
#include "refs.h"
#include "branch.h"
#include "status.h"

int cmd_init(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    struct stat st;

    if (stat(".tiny-git", &st) == 0)
    {
        fprintf(stderr, "Repository already exists\n");
        return 1;
    }

    if (errno != ENOENT)
    {
        perror(".tiny-git");
        return 1;
    }
    if (mkdir_p(".tiny-git/objects") != 0)
        return 1;

    if (mkdir_p(".tiny-git/refs/heads") != 0)
        return 1;

    FILE *fp = fopen(".tiny-git/HEAD", "w");
    if (fp == NULL)
    {
        perror("HEAD");
        return 1;
    }
    if (fputs("ref: refs/heads/main\n", fp) == EOF)
    {
        perror("HEAD");
        fclose(fp);
        return 1;
    }
    if (fclose(fp) != 0)
    {
        perror("HEAD");
        return 1;
    }
    return 0;
}

int cmd_hash_object(int argc, char *argv[])
{
    int write_mode = 0;
    const char *filename;

    if (argc == 4 && strcmp(argv[2], "-w") == 0)
    {
        write_mode = 1;
        filename = argv[3];
    }
    else if (argc == 3)
    {
        filename = argv[2];
    }
    else
    {
        fprintf(stderr, "Usage: tiny-git hash-object [-w] <file>\n");
        return 1;
    }

    size_t len;
    unsigned char *data = read_file(filename, &len);

    if (data == NULL)
    {
        fprintf(stderr, "Could not read file: %s\n", filename);
        return 1;
    }

    char hash[41];

    int result;

    if (write_mode)
        result = write_object("blob", data, len, hash);
    else
        result = hash_object("blob", data, len, hash);

    if (result != 0)
    {
        fprintf(stderr, "Could not %s object\n",
                write_mode ? "write" : "hash");
        free(data);
        return 1;
    }

    printf("%s\n", hash);

    free(data);
    return 0;
}

int cmd_cat_file(int argc, char *argv[])
{
    if (argc != 4 || (strcmp(argv[2], "-p") != 0 && strcmp(argv[2], "-t") != 0 && strcmp(argv[2], "-s") != 0))
    {
        fprintf(stderr, "Usage: tiny-git cat-file <-p|-t|-s> <hash>\n");
        return 1;
    }
    const char *hash = argv[3];
    char *type = NULL;
    unsigned char *data = NULL;
    size_t len = 0;

    if (read_object(hash, &type, &data, &len) != 0)
    {
        fprintf(stderr, "Could not read object: %s\n", hash);
        return 1;
    }

    if (strcmp(argv[2], "-p") == 0)
    {
        if (fwrite(data, 1, len, stdout) != len)
        {
            perror("stdout");
            free(type);
            free(data);
            return 1;
        }
    }
    else if (strcmp(argv[2], "-t") == 0)
    {
        printf("%s\n", type);
    }
    else if (strcmp(argv[2], "-s") == 0)
    {
        printf("%zu\n", len);
    }
    free(type);
    free(data);
    return 0;
}

int cmd_add(int argc, char *argv[])
{
    if (argc < 3)
    {
        return -1;
    }

    Index index;
    index_init(&index);

    if (index_load(&index) != 0)
    {
        index_free(&index);
        return -1;
    }
    for (int i = 2; i < argc; i++)
    {
        if (stage_path(&index, argv[i]) != 0)
        {
            index_free(&index);
            return -1;
        }
    }
    if (index_save(&index) != 0)
    {
        index_free(&index);
        return -1;
    }
    index_free(&index);
    return 0;
}

int cmd_write_tree(int argc, char *argv[])
{

    (void)argc;
    (void)argv;
    TreeList root = {0};

    Index index;
    index_init(&index);

    if (index_load(&index) != 0)
    {
        index_free(&index);
        return 1;
    }
    char out_hash[41];

    if (build_tree(&index, "", &root) != 0)
    {
        tree_list_free(&root);
        index_free(&index);
        return 1;
    }
    tree_list_sort(&root);

    if (write_tree_list(&root, out_hash) != 0)
    {
        tree_list_free(&root);
        index_free(&index);
        return 1;
    }
    printf("%s\n", out_hash);

    tree_list_free(&root);
    index_free(&index);
    return 0;
}

int cmd_commit(int argc, char *argv[])
{
    if (argc != 4 || strcmp(argv[2], "-m") != 0)
    {
        fprintf(stderr, "Usage: tiny-git commit -m <message>\n");
        return 1;
    }
    const char *message = argv[3];

    Index index;
    index_init((&index));

    if (index_load(&index) != 0)
    {
        fprintf(stderr, "Could not load index\n");
        index_free(&index);
        return 1;
    }

    TreeList root = {0};
    char new_tree_hash[41];
    if (build_tree(&index, "", &root) != 0)
    {
        fprintf(stderr, "Could not build tree\n");
        tree_list_free(&root);
        index_free(&index);
        return 1;
    }
    tree_list_sort(&root);
    if (write_tree_list(&root, new_tree_hash) != 0)
    {
        fprintf(stderr, "Could not write tree\n");
        tree_list_free(&root);
        index_free(&index);
        return 1;
    }

    tree_list_free(&root);
    index_free(&index);

    char branch_path[256];
    char parent_hash[41];
    int has_parent = 0;

    if (read_head(branch_path, sizeof(branch_path), parent_hash, &has_parent) != 0)
    {
        fprintf(stderr, "Could not read HEAD\n");
        return 1;
    }

    if (has_parent)
    {
        int unchanged = is_tree_unchanged(parent_hash, new_tree_hash);
        if (unchanged < 0)
        {
            fprintf(stderr, "Could not compare trees\n");
            return 1;
        }

        if (unchanged == 1)
        {
            printf("nothing to commit\n");
            return 0;
        }
    }
    char new_commit_hash[41];
    const char *parent = has_parent ? parent_hash : NULL;

    if (create_commit_object(new_tree_hash, parent, message, new_commit_hash) != 0)
    {
        fprintf(stderr, "Could not create commit\n");
        return 1;
    }
    if (update_ref(branch_path, new_commit_hash) != 0)
    {
        fprintf(stderr, "Could not update branch\n");
        return 1;
    }
    printf("[%s] %s\n", new_commit_hash, message);

    return 0;
}

int cmd_log(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    char commit_hash[41];
    if (git_head_commit(commit_hash) != 0)
    {
        fprintf(stderr, "Failed to resolve HEAD\n");
        return -1;
    }

    return print_commit_history(commit_hash);
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: tiny-git <command>\n");
        return 1;
    }
    const char *command = argv[1];
    if (strcmp(argv[1], "init") == 0)
    {
        return cmd_init(argc, argv);
    }
    if (strcmp(argv[1], "hash-object") == 0)
    {
        return cmd_hash_object(argc, argv);
    }
    if (strcmp(argv[1], "cat-file") == 0)
    {
        return cmd_cat_file(argc, argv);
    }
    if (strcmp(argv[1], "add") == 0)
    {
        return cmd_add(argc, argv);
    }
    if (strcmp(command, "write-tree") == 0)
    {
        return cmd_write_tree(argc, argv);
    }
    if (strcmp(command, "commit") == 0)
    {
        return cmd_commit(argc, argv);
    }
    if (strcmp(command, "log") == 0)
    {
        return cmd_log(argc, argv);
    }
    if (strcmp(argv[1], "branch") == 0)
    {
        if (argc == 2)
            return list_branch();

        if (argc == 3)
            return create_branch(argv[2]);

        fprintf(stderr, "Usage: mygit branch [name]\n");
        return 1;
    }
    else if (strcmp(argv[1], "checkout") == 0)
    {
        if (argc != 3)
        {
            fprintf(stderr, "Usage: mygit checkout <branch>\n");
            return 1;
        }

        return checkout_branch(argv[2]) != 0;
    }
    if (strcmp(command, "status") == 0)
    {
        return cmd_status();
    }
    fprintf(stderr, "Unknown command: %s\n", command);
    return 1;
}
