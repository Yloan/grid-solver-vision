#include <SDL2/SDL.h>
#include "network.h"

#define FPS 30
#define SIZE_NEURONNE_DISPLAY 10
#define SPEED_SCROLL 5
#define OFFSET 50

void draw_network(network *net, SDL_Renderer *renderer ,float yscroll, float x_scroll, int hovered, size_t numero_neuron_hovered, size_t numero_layer_hovered) {
    size_t parts_x = WINDOW_WIDTH / (net->nbLayers);
    int offset = OFFSET;

    SDL_Rect neuron_draw = { .x = 0, .y = (int)yscroll, .w = SIZE_NEURONNE_DISPLAY, .h = SIZE_NEURONNE_DISPLAY };

    for (size_t cur_x_part = 1; cur_x_part < net->nbLayers; cur_x_part++) {
        size_t parts_y = WINDOW_HEIGHT / net->layers[cur_x_part].neurons_size;
        size_t prev_parts_y = WINDOW_HEIGHT / net->layers[cur_x_part - 1].neurons_size;

        for (size_t cur_y_part = 0; cur_y_part < net->layers[cur_x_part].neurons_size; cur_y_part++) {
            neuron *n = &net->layers[cur_x_part].layer[cur_y_part];

            for (size_t k = 0; k < n->size; k++) {
                if (hovered == 0) {
                    if (n->weights[k] >= 0) SDL_SetRenderDrawColor(renderer, 80, 120, 255, 255);
                    else SDL_SetRenderDrawColor(renderer, 255, 80, 80, 255);
                } else {
                    if (numero_neuron_hovered == cur_y_part && numero_layer_hovered == cur_x_part) {
                        if (n->weights[k] >= 0) SDL_SetRenderDrawColor(renderer, 80, 120, 255, 255);
                        else SDL_SetRenderDrawColor(renderer, 255, 80, 80, 255);
                    } else {
                        SDL_SetRenderDrawColor(renderer, 60, 60, 60, 60);
                    }
                }

                SDL_RenderDrawLine(renderer,
                    (cur_x_part - 1) * parts_x + offset + 5 - x_scroll, k * prev_parts_y + offset + 5 - yscroll,
                    cur_x_part * parts_x + offset + 5 - x_scroll, cur_y_part * parts_y + offset + 5 - yscroll);
            }
        }
    }

    for (size_t cur_x_part = 0; cur_x_part < net->nbLayers; cur_x_part++) {
        size_t parts_y = WINDOW_HEIGHT / net->layers[cur_x_part].neurons_size;
        neuron_draw.x = cur_x_part * parts_x + offset - x_scroll;

        SDL_SetRenderDrawColor(renderer, 255 * cur_x_part / net->nbLayers, 200, 255 - 255 * cur_x_part / net->nbLayers, 255);

        for (size_t cur_y_part = 0; cur_y_part < net->layers[cur_x_part].neurons_size; cur_y_part++) {
            neuron_draw.y = cur_y_part * parts_y + offset - yscroll;
            if (hovered == 1 && numero_neuron_hovered == cur_y_part && numero_layer_hovered == cur_x_part) {
                SDL_SetRenderDrawColor(renderer, 80, 80, 80, 255); // dark gray
            } else if (hovered == 1) SDL_SetRenderDrawColor(renderer, 255 * cur_x_part / net->nbLayers, 200, 255 - 255 * cur_x_part / net->nbLayers, 255);
            SDL_RenderFillRect(renderer, &neuron_draw);
        }
    }
}

/*
 * Print the information of the network and display it using SDL
 */
void display_network(network *net, const char *title, int natural_scroll, int precision) {

    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;

    init_window(&window, &renderer, title);

    float y_scroll = 0.;
    float x_scroll = 0.;

    int x_mouse = -1, y_mouse = -1;
    int has_clicked = 0;

    int running = 1;
    SDL_Event event;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = 0;
            if (event.type == SDL_KEYDOWN) {
                if (event.key.keysym.sym == SDLK_ESCAPE) running = 0;
            }
            if (event.type == SDL_MOUSEWHEEL) {
                y_scroll += (event.wheel.preciseY * SPEED_SCROLL * natural_scroll);
                x_scroll += (event.wheel.preciseX * SPEED_SCROLL);
            }
            if (event.type == SDL_MOUSEMOTION) {
                x_mouse = event.motion.x;
                y_mouse = event.motion.y;
            }
            if (event.type == SDL_MOUSEBUTTONDOWN) {
                if (event.button.button == 1) {
                    has_clicked = 1;
                }
            }
        }
        size_t numero_neuron_hovered = 0;
        size_t numero_layer_hovered = 0;
        int hovered = 0;
        handle_event(net, x_mouse, y_mouse, y_scroll, x_scroll, &hovered, &numero_neuron_hovered, &numero_layer_hovered, precision);

        if (hovered == 1 && has_clicked == 1) {
            print_neuron(&net->layers[numero_layer_hovered].layer[numero_neuron_hovered]);
            has_clicked = 0;
        }

        SDL_SetRenderDrawColor(renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
        SDL_RenderClear(renderer);

        SDL_SetRenderDrawColor(renderer, 255, 255, 255, SDL_ALPHA_OPAQUE);
        draw_network(net, renderer, y_scroll, x_scroll, hovered, numero_neuron_hovered, numero_layer_hovered);

        SDL_RenderPresent(renderer);

        SDL_Delay(1000 / FPS);
    }

    terminate(window, renderer);

}
