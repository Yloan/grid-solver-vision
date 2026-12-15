#include "network.h"
#include <math.h>
#include <stdio.h>
#include "data.h"

double sigmoid(double z) {
    return (1. / (1. + exp(-z)));
}

double derivativeSigmoid(double z) {
    double s = sigmoid(z);
    return s * (1 - s);
}

/*
 * Return an array of size size random values, uniform belonging to [-limit, limit] with
 * limit = sqrt(6 / (n_in + n_out)) -- Xavier/Glorot
 */
double *get_n_RandomValues(size_t size, size_t n_out) {
    double *randoms = calloc(size, sizeof(double));
    if (!randoms) {
        printf("Error: calloc failed.\n");
        return NULL;
    }

    double limit = sqrt(6.0 / (double)(size + n_out));
    for (size_t n = 0; n < size; n++)
        randoms[n] = (((double)rand() / RAND_MAX) * 2. - 1.) * limit;

    return randoms;
}

int is_int(const char *s) {
    if (s[0] == '\0') return  0;
    for (size_t i = 0; s[i] != '\0'; i++) {
        char c = s[i];
        if ((c < '0') || (c > '9')) return 0;
    }
    return 1;
}

void print_help(const char *prog) {
    printf(
        "Usage: %s [A B] [options]\n"
        "\n"
        "Train a small neural network (2-4-1) to compute XNOR, then evaluate it.\n"
        "\n"
        "Arguments:\n"
        "  A B                         Two inputs (0 or 1) to feed to the network.\n"
        "                              Default: A = 0, B = 1.\n"
        "\n"
        "Options:\n"
        "  -d                          Display the network in a window (SDL).\n"
        "                              Hover a neuron to highlight its connections,\n"
        "                              click it to print its weights and bias.\n"
        "                              Scroll to move around. Press ESC to quit.\n"
        "  -p                          Print the structure of the network\n"
        "                              (number of neurons in each layer).\n"
        "  --precision N               Hover tolerance, in pixels, around a neuron.\n"
        "                              The higher N is, the less precise you have to be.\n"
        "                              Default: 5. Only useful with -d.\n"
        "  --perf                      Print the success rate of the network on the\n"
        "                              training set.\n"
        "  --truth-table               Print the output of the network for all\n"
        "                              the possible inputs.\n"
        "  --entertainment-iterations N\n"
        "                              Number of training iterations (epochs).\n"
        "                              Default: 1000.\n"
        "  -h                          Show this help and exit.\n"
        "\n"
        "Examples:\n"
        "  %s 1 1 --truth-table\n"
        "  %s 0 1 --perf -p\n"
        "  %s -d --precision 15\n"
        "  %s --entertainment-iterations 50000 --perf\n",
        prog, prog, prog, prog, prog);
}

/*
 * Return an allocated array
 */
double *softmax(double *z, size_t n) {
	if (!z || n == 0)
		return NULL;

	double tot = 0.;
	double *a = calloc(n, sizeof(double));
	if (!a)
		return NULL;

	double max = z[0];
	for (size_t k = 0; k < n; k++)
		if (z[k] > max)
			max = z[k];

	for (size_t k = 0; k < n; k++) {
		a[k] = exp(z[k] - max);
		tot += a[k];
	}

	for (size_t k = 0; k < n; k++) {
		a[k] = a[k] / tot;
	}

	return a;
}


void shuffle(InfoTraining *data) {
    if (!data || data->n < 2)
        return;

    for (size_t i = data->n - 1; i > 0; i--) {
        size_t j = (size_t)rand() % (i + 1);

        SDL_Surface *tmp_sur = data->images[i];
        data->images[i] = data->images[j];
        data->images[j] = tmp_sur;

        Uint8 tmp_tar = data->target[i];
        data->target[i] = data->target[j];
        data->target[j] = tmp_tar;
    }
}
