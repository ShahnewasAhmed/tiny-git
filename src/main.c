#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>

#include "utils.h"
#include "object.h"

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
    if (argc != 4 || strcmp(argv[2], "-w") != 0)
    {
        fprintf(stderr, "Usage: mygit hash-object -w <file>\n");
        return -1;
    }
    const char *filename = argv[3];
    size_t len;
    unsigned char *data = read_file(filename, &len);

    if (data == NULL)
    {
        fprintf(stderr, "Could not read file: %s\n", filename);
        return -1;
    }

    char hash[41];
    if (write_object("blob", data, len, hash) != 0)
    {
        fprintf(stderr, "Could not write object\n");
        free(data);
        return -1;
    }
    printf("%s\n", hash);
    free(data);
    return 0;
}

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: mygit <command>\n");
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
    fprintf(stderr, "Unknown command: %s\n", command);
    return 1;
}
