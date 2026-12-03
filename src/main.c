#include <stdio.h>
#include <string.h>
#include "utils.h"
#include <sys/stat.h>
#include <errno.h>

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Usage: mygit <command>\n");
        return 1;
    }
    const char *command = argv[1];
    if (strcmp(command, "init") == 0)
    {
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
    fprintf(stderr, "Unknown command: %s\n", command);
    return 1;
}
