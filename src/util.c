#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <stdlib.h>
#include "utils.h"

int mkdir_p(const char *path)
{

    char *copy = strdup(path);
    if (copy == NULL)
    {
        perror("strdup");
        return -1;
    }
    size_t len = strlen(copy);
    while (len > 1 && copy[len - 1] == '/')
    {
        copy[--len] = '\0';
    }
    for (char *p = copy + 1; *p; p++)
    {
        if (*p == '/')
        {
            *p = '\0';
            if (mkdir(copy, 0755) != 0 && errno != EEXIST)
            {
                perror(copy);
                free(copy);
                return -1;
            }
            struct stat st;
            if (stat(copy, &st) != 0 || !S_ISDIR(st.st_mode))
            {
                fprintf(stderr, "%s is not a directory\n", copy);
                free(copy);
                return -1;
            }
            *p = '/';
        }
    }
    if (mkdir(copy, 0755) != 0 && errno != EEXIST)
    {
        perror(copy);
        free(copy);
        return -1;
    }
    struct stat st;
    if (stat(copy, &st) != 0 || !S_ISDIR(st.st_mode))
    {
        fprintf(stderr, "%s is not a directory\n", copy);
        free(copy);
        return -1;
    }
    free(copy);
    return 0;
}