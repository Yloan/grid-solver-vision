#include "solver.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>


int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "usage: %s <grid file> <word>\n", argv[0]);
        return 1;
    }
    char *path = argv[1];
    char *word = argv[2];
    FILE *f = fopen(path, "r");
    if (!f) {
        fprintf(stderr, "error: cannot open '%s'\n", path);
        return 1;
    }
    char *line = NULL;
    size_t cap = 0;
    char *grid = NULL;
    size_t w = 0;
    size_t h = 0;
    while (getline(&line, &cap, f) != -1) {
        line[strcspn(line, "\r\n")] = '\0';
        if (line[0] == '\0') continue;
        if (h == 0) w = strlen(line);
        else if (strlen(line) != w){
            fprintf(stderr, "error: all lines of the grid must \
                have the same length\n");
            free(grid);
            free(line);
            fclose(f);
            return 1;
        }
        char *tmp = realloc(grid, (h + 1) * w);
        if (!tmp) {
            fprintf(stderr, "error: out of memory\n");
            free(grid);
            free(line);
            fclose(f);
            return 1;
        }
        grid = tmp;
        memcpy(grid + h * w, line, w);
        h++;
    }
    free(line);
    fclose(f);
    if (w < 5 || h < 5) {
        fprintf(stderr, "error: the grid must be at least 5x5\n");
        free(grid);
        return 1;
    }
    uint64_t res = solver(word, grid, (uint32_t)w, (uint32_t)h);
    free(grid);
    if (res == UINT64_MAX) {
        printf("Not Found\n");
        return 0;
    }
    unsigned row0;
    unsigned col0;
    unsigned row1;
    unsigned col1;
    decode_coords(res, row0, col0, row1, col1);
    printf("(%u,%u)(%u,%u)\n", col0, row0, col1, row1);
    return 0;
}
