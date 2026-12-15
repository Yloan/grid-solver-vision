#include "SDL_events.h"
#include "SDL_render.h"
#include "SDL_stdinc.h"
#include "SDL_video.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdlib.h>

#include "gui/colors.h"
#include "gui/constants.h"
#include "gui/fonts.h"
#include "gui/scenes.h"
#include "gui/utils.h"

#define FPS 60
// #define DEBUG

#define FONT_LOC "src/gui/assets/Inter.ttf"

#define HEX_WHITE 0xffffff
#define HEX_BLACK 0x000000

const struct Palette * palette = &palette_blue;

static struct Scene * current_scene = &home_scene;
static struct Scene * next_scene = NULL;
static SDL_Renderer * renderer = NULL;
/** true on success, false on error */
bool set_next_scene(struct Scene * s, void * args) {
    if (!next_scene) {
        next_scene = s;
        s->init(renderer, palette, args);
        return true;
    }
    return false;
}

void copy_color(SDL_Color * dst, const SDL_Color * src) {
    dst->r = src->r;
    dst->g = src->g;
    dst->b = src->b;
    dst->a = src->a;
}

int main(void) {
  SDL_ExitNotOn(SDL_Init(SDL_INIT_VIDEO), 0, "sdl_init");
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

  TTF_ExitOn(TTF_Init(), -1, "ttf_init");

  SDL_Window * window = SDL_CreateWindow("falcon", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI );
  SDL_ExitOn(window, NULL, "create_window");


  renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
  SDL_ExitOn(renderer, NULL, "create_renderer");

  SDL_RenderSetLogicalSize(renderer, WINDOW_WIDTH, WINDOW_HEIGHT);
  init_constants(renderer);
  init_fonts();
  // ExitOn(load_font(&font_registry.inter_16, FONT_LOC, 16), EXIT_FAILURE, "failed to load font (inter)");

  info("started");

  current_scene->init(renderer, palette, NULL);

  SDL_Event event;

  Uint64 last = SDL_GetPerformanceCounter();
  loop {
    SDL_SetRenderDrawColorColor(renderer, palette_neutral.c50);
    SDL_ExitNotOn(SDL_RenderClear(renderer), 0, "renderclear");

    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_QUIT) goto quit;
      if (current_scene->event_handler) current_scene->event_handler(&event);
    }

    current_scene->pre_render(renderer);
    SDL_RenderPresent(renderer);

    Uint64 now = SDL_GetPerformanceCounter();
    double delta = ((double)(now - last) / SDL_GetPerformanceFrequency() * 1000);
    if (current_scene->post_render) current_scene->post_render(delta);

    last = now;

    if (next_scene != NULL) {
        current_scene = next_scene;
        next_scene = NULL;
    }
  }
  goto quit;
quit:
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  TTF_Quit();
  SDL_Quit();
  return EXIT_SUCCESS;
}
