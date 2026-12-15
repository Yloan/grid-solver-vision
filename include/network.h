#ifndef NETWORK_H
#define NETWORK_H

#include "data.h"
#include <stdlib.h>
#include <SDL2/SDL.h>

#define WINDOW_WIDTH 800
#define WINDOW_HEIGHT 600

typedef struct {
    double *weights;
    size_t size; // size of the weights or the layers

    double biais;
} neuron;

typedef struct {
    neuron *layer;
    size_t neurons_size; // size of the array neuron *layer
} layer;

typedef struct {
    layer *layers;
    size_t nbLayers;
} network;

// Network file

int init_neuron(neuron *n, size_t size, size_t n_out);
int getOutputNeuron(double *a, double *input, size_t input_size, neuron n);
void print_neuron(neuron *n);

layer *init_layer(size_t size, size_t s_neurons);
double *get_array_input_for_layer(layer *l, double *inputs, size_t size_input);
void print_layer(layer *l);

network *make_network(size_t *sizes_layers, size_t nbLayers);
void destroy_network(network *net);
void print_network(network *net);

double *forward(network *net, double *input, size_t size_input);
double learn(network *net, double *input, double *target, double lr, double **a, double **z, double **deltas);
int training(network *net, double *inputs, double *targets, size_t iterations, size_t in_size, size_t out_size, size_t size_examples, double l, InfoTraining *data);
double test_perf_xnor(network *net, double *inputs, double *targets, size_t iterations, size_t in_size, size_t out_size, size_t size_examples);
int save_network(network *net, const char *filename);
int load_network(network *net, const char *filename);


// Helper file

double sigmoid(double z);
double derivativeSigmoid(double z);
double *get_n_RandomValues(size_t size, size_t n_out);
int is_int(const char *s);
void print_help(const char *prog);
double *softmax(double *z, size_t n);
void shuffle(InfoTraining *data);

// window
void init_window(SDL_Window **window, SDL_Renderer **renderer, const char *title);
void terminate(SDL_Window *window, SDL_Renderer *renderer);

// display
void draw_network(network *net, SDL_Renderer *renderer ,float yscroll, float x_scroll, int hovered, size_t numero_neuron_hovered, size_t numero_layer_hovered);
void display_network(network *net, const char *title, int natural_scroll, int precision);

// events display
void handle_event(network *net, int x, int y,float yscroll, float x_scroll, int *hovered, size_t *neuron_number, size_t *layer_number, int precision);

#endif /* NETWORK_H */
