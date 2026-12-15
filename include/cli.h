#ifndef CLI_H
#define CLI_H

#include <stddef.h>

typedef struct {
    int print_sdl; //print in SDL
    int print_networks; //print the networks
    int precisions; //value by default -1
    double entry_a;
    double entry_b;
    size_t iterations; // value by default 1000
    int perf; // 0 or 1
    int truth_table; // 0 or 1
} options;

void init_cli(options *to_be_initialise);
int parsing_cli(options *base, int argc, const char *argv[]);

#endif /* CLI_H */
