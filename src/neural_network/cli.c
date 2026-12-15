#include "cli.h"
#include "network.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <limits.h>

#define FLAG_DISPLAY "-d"
#define FLAG_PRINT "-p"
#define FLAG_PRECISION_INPUT "--precision"
#define FLAG_PERFORMANCE "--perf"
#define FLAG_HELP "-h"
#define FLAG_TRUTH_TABLE "--truth-table"
#define FLAG_ITERATION "--entertainment-iterations"

static int parse_int(const char *s, int *result) {
    if (!is_int(s)) return 0;

    char *end;
    errno = 0;
    long value = strtol(s, &end, 10);
    if (errno == ERANGE || *end != '\0' || value < 0 || value > INT_MAX)
        return 0;

    *result = (int)value;
    return 1;
}

void init_cli(options *to_be_initialise){
    if(!to_be_initialise) return;
    to_be_initialise->print_networks = 0;
    to_be_initialise->precisions = -1;
    to_be_initialise->print_sdl = 0;
    to_be_initialise->entry_a = 0.;
    to_be_initialise->entry_b = 1.;
    to_be_initialise->perf = 0;
    to_be_initialise->truth_table = 0;
    to_be_initialise->iterations = 1000;
}

int parsing_cli(options *base, int argc, const char *argv[]){
    init_cli(base);

    int index = 0;
    for (int n = 1; n < argc; n++) {
        if (strcmp(FLAG_HELP, argv[n]) == 0) {
            return 2;
        }

        else if (strcmp(FLAG_DISPLAY, argv[n]) == 0) {
            base->print_sdl = 1;
        }

        else if (strcmp(FLAG_PRINT, argv[n]) == 0) {
            base->print_networks = 1;
        }


        else if (strcmp(FLAG_PRECISION_INPUT, argv[n]) == 0) {
            if (n+1 == argc || !parse_int(argv[n + 1], &base->precisions)) {
                fprintf(stderr, "Error: --precision needs an integer "
                    "between 0 and %d.\n", INT_MAX);
                return 1;
            }
            n++;
        }
        else if (strcmp(FLAG_PERFORMANCE, argv[n]) == 0) base->perf = 1;
        else if (strcmp(FLAG_TRUTH_TABLE, argv[n]) == 0) base->truth_table = 1;
        else if (strcmp(FLAG_ITERATION, argv[n]) == 0) {
            int iterations;
            if (n+1 == argc || !parse_int(argv[n + 1], &iterations)
                || iterations == 0) {
                fprintf(stderr, "Error: --entertainment-iterations needs "
                                "an integer between 1 and %d.\n", INT_MAX);
                return 1;
            }
            base->iterations = iterations;
            n++;
        }
        else if(is_int(argv[n])){
            int entry;
            if (!parse_int(argv[n], &entry)) {
                fprintf(stderr, "Error: entries must be integers "
                    "between 0 and %d.\n", INT_MAX);
                return 1;
            }
            if(index == 0){
                base->entry_a = entry;
                index++;
            }
            else if(index == 1){
                base->entry_b = entry;
                index++;
            }
            else{
                fprintf(stderr, "Error: too many entries.\n");
                return 1;
            }
        }
        else{
            fprintf(stderr, "Error: %s unknown\n", argv[n]);
            return 1;
        }
    }
    if(index == 1){
        fprintf(stderr, "Error: entry 2 is empty\n");
        return 1;
    }

    return 0;
}
