#pragma once
#include "SDL_render.h"
#include "gui/colors.h"
#include <SDL2/SDL.h>
#include <stdbool.h>

typedef struct Scene {
    int (*init)(SDL_Renderer * renderer, const Palette * palette, void * args);
    int (*event_handler)(SDL_Event * event);
    int (*pre_render)(SDL_Renderer * renderer);
    int (*post_render)(float delta);
    void * data;
} Scene;

extern struct Scene home_scene;
extern struct Scene preview_scene;
extern struct Scene display_scene;
extern struct Scene palettes_scene;
bool set_next_scene(struct Scene * s, void * args);