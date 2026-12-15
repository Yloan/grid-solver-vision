#include "network.h"
#include <SDL2/SDL.h>

#define SIZE_NEURONNE_DISPLAY 10
#define SPEED_SCROLL 5
#define OFFSET 50
#define PRECISION_HOVER 5

/*
 * Return wether a coordonnées x,y is inside a rectangle Rect
 */
static int is_inside(SDL_Rect *rect, int x, int y, int precisions) {
    return x >= rect->x - precisions && x < rect->x + rect->w + precisions &&
           y >= rect->y - precisions && y < rect->y + rect->h + precisions;
}

void handle_event(network *net, int x, int y,float yscroll, float x_scroll, int *hovered, size_t *neuron_number, size_t *layer_number, int precision) {

    // Then get the current neuron hovered
    size_t parts_x = WINDOW_WIDTH / (net->nbLayers);
    int offset = OFFSET;
    int preci = precision == -1 ? PRECISION_HOVER : precision;

    SDL_Rect neuron_draw = { .x = 0, .y = (int)yscroll, .w = SIZE_NEURONNE_DISPLAY, .h = SIZE_NEURONNE_DISPLAY };

    for (size_t cur_x_part = 0; cur_x_part < net->nbLayers; cur_x_part++) {
        size_t parts_y = WINDOW_HEIGHT / net->layers[cur_x_part].neurons_size;
        neuron_draw.x = cur_x_part * parts_x + offset - x_scroll;

        for (size_t cur_y_part = 0; cur_y_part < net->layers[cur_x_part].neurons_size; cur_y_part++) {
            neuron_draw.y = cur_y_part * parts_y + offset - yscroll;

            if (is_inside(&neuron_draw, x, y, preci)) {
                *hovered = 1;
                *neuron_number = cur_y_part;
                *layer_number = cur_x_part;
            }
        }
    }
}
