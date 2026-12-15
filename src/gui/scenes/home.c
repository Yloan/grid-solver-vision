#include "gui/animations.h"
#include "gui/button.h"
#include "gui/colors.h"
#include "gui/constants.h"
#include "gui/fonts.h"
#include "gui/renderers.h"
#include "gui/utils.h"
#include "gui/scenes.h"
#include "gui/files_explorer.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>

#define BUTTON_MARGIN 20
#define QUIT_WIDTH 100
#define QUIT_HEIGHT 40
#define PALETTE_WIDTH 100
#define PALETTE_HEIGHT 40

typedef struct Home {
    SDL_Color background;
    Button quit;
    Button palette;

    struct {
        SDL_Rect dimensions;
        SDL_Color color;

        bool visible;
        Button button;
    } container;
} Home;

static Home home = {0};

static void upload_on_click(void) {
    char * file = getInputFile();
    if (file != NULL) {
        info("handing off to preview_scene with path: %s", file);
        set_next_scene(&preview_scene, file);
    }
    
}

static void quit_on_click(void) {
    SDL_Event event = {.type = SDL_QUIT};
    if (SDL_PushEvent(&event) < 0) err("push_event (quit) failed with error: %s", SDL_GetError());
}

static void palette_on_click(void) {
    if (set_next_scene(&palettes_scene, NULL)) {
        info("handing off to palettes_scene");
        SDL_SetCursor(cursors_default);
    }
}

int init_home(SDL_Renderer * renderer, const Palette * palette, void * args) {
    (void)args;

    button_destroy(&home.container.button);
    button_destroy(&home.quit);
    button_destroy(&home.palette);
    home = (Home){0};

    home.background = palette_neutral.c50;

    home.container.color = WHITE_COLOR;
    home.container.visible = false;

    int lw, lh;
    SDL_RenderGetLogicalSize(renderer, &lw, &lh);
    debug("logical %dx%d, consts %dx%d\n", lw, lh, WINDOW_WIDTH, WINDOW_HEIGHT);

    SDL_Rect dimensions = {0, 0, 120, 40};
    center_rect(&dimensions, WINDOW_WIDTH, WINDOW_HEIGHT);
    button_init(&home.container.button, renderer, palette, "Upload Grid", dimensions, upload_on_click);

    SDL_Rect quit = {BUTTON_MARGIN, BUTTON_MARGIN, QUIT_WIDTH, QUIT_HEIGHT};
    button_init(&home.quit, renderer, palette, "Quit", quit, quit_on_click);

    SDL_Rect palette_dimensions = {
        WINDOW_WIDTH - BUTTON_MARGIN - PALETTE_WIDTH,
        BUTTON_MARGIN,
        PALETTE_WIDTH,
        PALETTE_HEIGHT,
    };
    button_init(&home.palette, renderer, palette, "Palette", palette_dimensions, palette_on_click);
    return EXIT_SUCCESS;
}

static Button * const buttons[] = {&home.container.button, &home.quit, &home.palette};
#define BUTTONS_COUNT (sizeof(buttons) / sizeof(buttons[0]))

int event_handler(SDL_Event * event) {
    buttons_handle_event(buttons, BUTTONS_COUNT, event);
    return EXIT_SUCCESS;
}

int post_render(float delta) {
    buttons_tick(buttons, BUTTONS_COUNT, delta);
    return EXIT_SUCCESS;
}

int pre_render(SDL_Renderer * renderer) {
    for (size_t i = 0; i < BUTTONS_COUNT; i++) {
        button_render(renderer, buttons[i]);
    }
    return EXIT_SUCCESS;
}

struct Scene home_scene = {
    .data = NULL,
    .event_handler = event_handler,
    .init = init_home,
    .pre_render = pre_render,
    .post_render = post_render
};
