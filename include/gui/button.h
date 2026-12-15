#pragma once
#include "gui/animations.h"
#include "gui/colors.h"
#include "gui/renderers.h"
#include <SDL2/SDL.h>
#include <stdbool.h>

typedef struct Button {
    bool visible;
    bool enabled;
    SDL_Rect dimensions;
    SDL_Color color;
    const Palette * palette;

    void (*on_click)(void);

    struct {
        Animation color_in;
        Animation color_out;
    } animations;

    struct {
        SDL_Color color;
        Text rendered;
        SDL_Rect pos;
    } text;
} Button;

int button_init(Button * button, SDL_Renderer * renderer, const Palette * palette,
                char * label, SDL_Rect dimensions, void (*on_click)(void));
void button_destroy(Button * button);
void button_hover(Button * button, hover_states state);
void button_tick(Button * button, float delta);
void button_render_label(SDL_Renderer * renderer, Button * button, Text * label, SDL_Rect * label_pos);
void button_render(SDL_Renderer * renderer, Button * button);

bool buttons_hover(Button * const * buttons, size_t count, int x, int y);
bool buttons_handle_event(Button * const * buttons, size_t count, SDL_Event * event);
void buttons_tick(Button * const * buttons, size_t count, float delta);

static inline bool coords_in(SDL_Rect * rect, int x, int y) {
    return (x >= rect->x) && (x <= (rect->x + rect->w)) && (y >= rect->y) && (y <= (rect->y + rect->h));
}

static inline bool button_contains(Button * button, int x, int y) {
    return button->visible && button->enabled && coords_in(&button->dimensions, x, y);
}
