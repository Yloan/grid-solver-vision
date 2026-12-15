#include "network.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "cli.h"

int main(int argc, const char *argv[]) {
    options opt;
    int verif = parsing_cli(&opt, argc, argv);
    if (verif == 2) {
        print_help(argv[0]);
        return 0;
    }
    else if (verif == 1) {
        print_help(argv[0]);
        return 1;
    }
    double input[2] = { opt.entry_a, opt.entry_b };
    size_t sizes_layers[] = { 2, 4, 1};
    network *net = make_network(sizes_layers, 2);
    if (!net) return 1;

    double train_in[4][2]  = { {0,0}, {0,1}, {1,0}, {1,1}};
    double train_out[4][1] = { {1}, {0}, {0}, {1}};

    struct timespec start, end;
    clock_gettime(CLOCK_MONOTONIC, &start);
    if (training(net, &train_in[0][0], &train_out[0][0],
            opt.iterations, 2, 1, 4, 2.0, NULL)) {
        destroy_network(net);
        return 1;
    }
    clock_gettime(CLOCK_MONOTONIC, &end);
    double elapsed =
        (end.tv_sec - start.tv_sec) +
        (end.tv_nsec - start.tv_nsec) / 1e9;

    printf("Training takes %.9f sec.\n", elapsed);

    double *res = forward(net, input, 2);
    if (!res) {
        destroy_network(net);
        return 1;
    }

    printf("%.0f XNOR %.0f = %.0f\n", input[0], input[1], res[0]);

    if (opt.perf == 1) {
        printf("The success rate for this neural network is: %.2f%%.\n",
            test_perf_xnor(net, &train_in[0][0],
            &train_out[0][0], opt.iterations, 2, 1, 4) * 100);
    }

    if (opt.print_networks == 1) {
        print_network(net);
    }

    if (opt.truth_table == 1) {
        printf("\n======================================\n\tTRUTH TABLE\n");
        for (double i = 0.; i < 2.; i+=1.)
            for (double j = 0.; j < 2.; j+=1.) {
                double in[2]= {i, j};
                free(res);
                res = forward(net, in, 2);
                if (!res) {
                    destroy_network(net);
                    return 1;
                }
                printf("%.0f XNOR %.0f = %.0f\n", in[0], in[1], res[0]);
            }

        printf("======================================\n");
    }

    if (opt.print_sdl == 1) {
        // printf("network will be displayed.\n");
        display_network(net, "(!A && !B) + (A && B) network",
            -1, opt.precisions);
        // printf("network has been displayed.\n");
    }

    free(res);
    destroy_network(net);
    return 0;
}
