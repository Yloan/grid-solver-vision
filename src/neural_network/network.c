#include "network.h"
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <err.h>

#define MODEL_PATH "network.net"

/*
 * Allocate a neuron with `size` random weigths
 */
int init_neuron(neuron *n, size_t size, size_t n_out) {
    if (size == 0 || !n) return 1;

    n->weights = get_n_RandomValues(size, n_out);
    if (!(n->weights)) return 1;
    n->size = size;

    n->biais = 0.;

    return 0;
}

/*
 * Print the weights and the bias of a neuron
 */
void print_neuron(neuron *n) {
    if (!n) {
        printf("Neuron: NULL\n");
        return;
    }

    printf("Neuron (%zu weights) : [", n->size);
    for (size_t k = 0; k < n->size; k++) {
        printf("%.3f", n->weights[k]);
        if (k < n->size - 1) printf(", ");
    }
    printf("] | bias = %.3f\n", n->biais);
}


/*
 * Computes y and store it in a.
 * Return 1 if its failed, 0 otherwise.
 */
int getOutputNeuron(double *a, double *input, size_t input_size, neuron n) {
    if (!input || input_size != n.size || !(n.weights)) return 1;
    double z = 0.;

    for (size_t k = 0; k < input_size; k++) z+= ((n.weights[k]) * (input[k]));
    z+= n.biais;

    *a = sigmoid(z);
    return 0;
}

/*
 * return an array of double representing the output y of all neurons of the layer
 */
double *get_array_input_for_layer(layer *l, double *layer, size_t size_input) {
    size_t size = l->neurons_size;

    double *res = malloc(sizeof(double) * size);
    if (!res) {
        printf("Error: malloc failed.\n");
        return NULL;
    }

    for (size_t k = 0; k < size; k++) {
        if ( getOutputNeuron(&res[k], layer, size_input, (l->layer)[k]) == 1 ) {
            printf("Error: output computation failed.\n");
            free(res);
            return NULL;
        }
    }

    return res;
}

static void destroy_layer(layer *l) {
    if (!l) return;
    if (l->layer) {
        for (size_t k = 0; k < l->neurons_size; k++) free(l->layer[k].weights);
    }

    free(l->layer);
}

/*
 * return an allocated layer. Return NULL if it failed.
 */
layer *init_layer(size_t size, size_t s_neurons) {
    layer *l = malloc(sizeof(layer));
    if (!l) {
        printf("Error: malloc failed.\n");
        return NULL;
    }

    l->neurons_size = s_neurons;
    l->layer = calloc(s_neurons, sizeof(neuron));
    if (!(l->layer)) {
        printf("Error: calloc failed.\n");
        destroy_layer(l);
        free(l);
        return NULL;
    }

    for (size_t k = 0; k < s_neurons; k++) {
        if ( init_neuron(&(l->layer)[k], size, s_neurons) == 1) {
            printf("Error: init neuron failed.\n");
            destroy_layer(l);
            free(l);
            return NULL;
        }
    }

    return l;
}

/*
 * Print all the neurons of a layer
 */
void print_layer(layer *l) {
    if (!l) {
        printf("Layer: NULL\n");
        return;
    }

    printf("Layer with %zu neurons:\n", l->neurons_size);
    for (size_t k = 0; k < l->neurons_size; k++) {
        printf("  [%zu] ", k);
        print_neuron(&(l->layer)[k]);
    }
}


void destroy_network(network *net) {
    if (!net) return;

    layer *l = net->layers;
    for (size_t i = 0; i < net->nbLayers; i++) {
        layer *tmp = l;
        l++;
        destroy_layer(tmp);
    }

    free(net->layers);
    free(net);
}


/*
 * return an allocated network from the input
 */
network *make_network(size_t *sizes_layers, size_t nbLayers) {
    if (nbLayers < 1 || !sizes_layers) return NULL;

    srand(time(NULL)); // We init this here because we will only use it during this network creation

    network *net = calloc(1, sizeof(network));
    if (!net) {printf("Error during network making: malloc failed!\n"); return NULL;}

    net->layers = calloc(nbLayers + 1, sizeof(layer));
    if (!(net->layers)) {
        printf("Error: error during the layers' making.\n");
        destroy_network(net);
        return NULL;
    }
    net->nbLayers = 0;

    for (size_t i = 0; i < nbLayers; i++) {
        layer *l = init_layer(sizes_layers[i], sizes_layers[i + 1]);
        if (!l) {
            printf("Error: error during the layers' making.\n");
            destroy_network(net);
            return NULL;
        }
        net->layers[i] = *l;
        free(l);
        (net->nbLayers)++;
    }

    return net;
}

/*
 * Print the number of neurons of all layer in the network
 */
void print_network(network *net) {
    printf("\n===================================\nInputs layer has %lu neurons.\n", net->layers[0].layer->size);
    for (size_t l = 0; l < net->nbLayers - 1; l++) {
        printf("%lu. hidden layer number: %lu neurons.\n", l + 1,  net->layers[l].neurons_size);
    }
    printf("Output layer has %lu neurons.\n======================================\n", net->layers[net->nbLayers - 1].neurons_size);
}


/*
 * Push ìnput troughout the whole network
 */
double *forward(network *net, double *input, size_t size_input) {
    if (!net || !input || size_input != net->layers[0].layer[0].size) {
        printf("The input's size doesn't match with the network.\n");
        return NULL;
    }

    double *p = input;
    size_t s = size_input;

    for (size_t i_layer = 0; i_layer < net->nbLayers; i_layer++) {
        layer cur_layer = net->layers[i_layer];
        double *next;
        if (i_layer < net->nbLayers - 1) {
            next = get_array_input_for_layer(&cur_layer, p, s);
        } else {
            next = malloc(sizeof(double) * cur_layer.neurons_size);
            if (next) {
                for (size_t j = 0; j < cur_layer.neurons_size; j++) {
                    neuron *nr = &cur_layer.layer[j];
                    double z = nr->biais;
                    for (size_t k = 0; k < s; k++) z += nr->weights[k] * p[k];
                    next[j] = z;
                }
            }
        }
        if (p != input) free(p);

        if (!next) {
            printf("Error during the forward network process.\n");
            return NULL;
        }
        p = next;
        s = cur_layer.neurons_size;
    }

    size_t out_size = net->layers[net->nbLayers - 1].neurons_size;
    if (out_size == 1) {
        p[0] = sigmoid(p[0]);
        return p;
    }

    double *probabilities = softmax(p, out_size);
    free(p);
    return probabilities;
}


double learn(network *net, double *input, double *target, double lr, double **a, double **z, double **deltas) {
    if (!net || !input || !target || !a || !z || !deltas) return -1.;

    size_t nblayers = net->nbLayers;
    size_t in_size = net->layers[0].layer[0].size;
    double cost = 0.;

    memcpy(a[0], input, in_size * sizeof(double));

    // first we need to calculate z and a and store them
    for (size_t l = 0; l < nblayers; l++) {
        size_t n = net->layers[l].neurons_size;
        for (size_t j = 0; j < n; j++) {
            neuron *nr = &net->layers[l].layer[j];
            double s = nr->biais;
            for (size_t k = 0; k < nr->size; k++) s += nr->weights[k] * a[l][k];
            z[l][j] = s;
            if (l < nblayers - 1)
            	a[l + 1][j] = sigmoid(s);
        }

        if (l == nblayers - 1 && n == 1) {
            a[l + 1][0] = sigmoid(z[l][0]);
        } else if (l == nblayers - 1) {
        	double *s = softmax(z[l], n);
         	if (!s)
          		return -1.;
            memcpy(a[l + 1], s, n * sizeof(double));
            free(s);
        }
    }

    // Then calulate the errors for the last layers and then the others
    size_t last = nblayers - 1;
    for (size_t j = 0; j < net->layers[last].neurons_size; j++) {
        double out = a[last + 1][j];
        if (target[j] > 0.)
            cost -= log(out > 1e-15 ? out : 1e-15);
        else if (net->layers[last].neurons_size == 1)
            cost -= log(1. - out > 1e-15 ? 1. - out : 1e-15);
        deltas[last][j] = a[last + 1][j] - target[j];
    }

    // backpropagate the deltas
    for (size_t l = nblayers - 1; l-- > 0; ) {
        for (size_t i = 0; i < net->layers[l].neurons_size; i++) {
            double acc = 0.;
            for (size_t j = 0; j < net->layers[l + 1].neurons_size; j++) {
                acc+= (net->layers[l + 1].layer[j].weights[i] * deltas[l + 1][j]);
            }
            deltas[l][i] = acc * derivativeSigmoid(z[l][i]);
        }
    }

    // Then modify weight and biais in consequences (gradient's step)
    for (size_t l = 0; l < nblayers; l++) {
        for (size_t i = 0; i < net->layers[l].neurons_size; i++) {
            neuron *n = &net->layers[l].layer[i];
            n->biais -= (lr * deltas[l][i]);
            for (size_t k = 0; k < n->size; k++) {
                n->weights[k] -= (lr * deltas[l][i] * a[l][k]);
            }
        }
    }

    return cost;
}

int training(network *net, double *inputs, double *targets, size_t iterations, size_t in_size, size_t out_size, size_t size_examples, double l, InfoTraining *data) {
    int ok = 0;
    size_t nblayers = net->nbLayers;
    double **a = calloc(nblayers + 1, sizeof(double *));
    double **z = calloc(nblayers, sizeof(double *));
    double **deltas = calloc(nblayers, sizeof(double *));
    if (!deltas || !z || !a)
        goto end;

    a[0] = calloc(in_size, sizeof(double));
    if (!a[0])
        goto end;

    for (size_t l = 0; l < nblayers; l++) {
        size_t n = net->layers[l].neurons_size;
        deltas[l] = calloc(n, sizeof(double));
        a[l + 1] = calloc(n, sizeof(double));
        z[l] = calloc(n, sizeof(double));
        if (!a[l + 1] || !z[l] || !deltas[l])
            goto end;
    }

    for (size_t n = 0; n < iterations; n++) {
        double cost_moy = 0.;
        for (size_t i = 0; i < size_examples; i++) {
            double c = learn(net, inputs + i*in_size, targets + i*out_size, l, a, z, deltas);
            if (c < 0.)
                goto end;
            cost_moy += c;
        }
        if (data) {
            if (save_network(net, MODEL_PATH) == 0)
                printf("Network saved to %s.\n", MODEL_PATH);

            shuffle(data);
        }
        printf("cost -> %.5f\n", cost_moy / size_examples);
    }
    ok = 1;
end:
    if (a) {
        for (size_t l = 0; l < nblayers + 1; l++) free(a[l]);
        free(a);
    }
    if (z) {
        for (size_t l = 0; l < nblayers; l++) free(z[l]);
        free(z);
    }
    if (deltas) {
        for (size_t l = 0; l < nblayers; l++) free(deltas[l]);
        free(deltas);
    }
    return ok ? 0 : 1;
}

double test_perf_xnor(network *net, double *inputs, double *targets, size_t iterations, size_t in_size, size_t out_size, size_t size_examples) {
    int sucess = 0;
    for (size_t n = 0; n < iterations; n++) {
        for (size_t i = 0; i < size_examples; i++) {
            double *res = forward(net, inputs + i * in_size, in_size);
            if (!res)
                continue;
            for (size_t o = 0; o < out_size; o++) {
                int tr;
                if (res[o] > 0.5) { // target result = 1
                    tr = targets[i * out_size + o] > 0.5;
                } else tr = targets[i * out_size + o] <= 0.5;
                sucess += tr;
            }
            free(res);
        }
    }
    return (double)sucess / ((double)iterations * (double)size_examples * (double)out_size);
}
