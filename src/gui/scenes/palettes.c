#include "gui/button.h"
#include "gui/colors.h"
#include "gui/constants.h"
#include "gui/renderers.h"
#include "gui/scenes.h"
#include "gui/utils.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>

#define BUTTON_MARGIN 20
#define BACK_WIDTH 100
#define BACK_HEIGHT 40
#define BACK_Y (WINDOW_HEIGHT - BACK_HEIGHT - BUTTON_MARGIN)

#define COLUMNS 7
#define SWATCH_WIDTH 110
#define SWATCH_HEIGHT 60
#define SWATCH_GAP 13
#define RING_OFFSET 3
#define RING_THICKNESS 2

static const struct {
    char * name;
    const Palette * palette;
} choices[] = {
    {"Red", &palette_red},         {"Orange", &palette_orange},   {"Amber", &palette_amber},
    {"Yellow", &palette_yellow},   {"Lime", &palette_lime},       {"Green", &palette_green},
    {"Emerald", &palette_emerald}, {"Teal", &palette_teal},       {"Cyan", &palette_cyan},
    {"Sky", &palette_sky},         {"Blue", &palette_blue},       {"Indigo", &palette_indigo},
    {"Violet", &palette_violet},   {"Purple", &palette_purple},   {"Fuchsia", &palette_fuchsia},
    {"Pink", &palette_pink},       {"Rose", &palette_rose},       {"Slate", &palette_slate},
    {"Gray", &palette_gray},       {"Zinc", &palette_zinc},       {"Neutral", &palette_neutral},
    {"Stone", &palette_stone},     {"Mauve", &palette_mauve},     {"Olive", &palette_olive},
    {"Mist", &palette_mist},       {"Taupe", &palette_taupe},
};
#define CHOICES_COUNT (sizeof(choices) / sizeof(choices[0]))
#define BUTTONS_COUNT (CHOICES_COUNT + 1)

typedef struct Palettes {
    SDL_Renderer * renderer;
    Button swatches[CHOICES_COUNT];
    Button back;
    Button * buttons[BUTTONS_COUNT];
} Palettes;

static Palettes palettes = {0};

static void back_on_click(void) {
    if (set_next_scene(&home_scene, NULL)) {
        info("going back to home_scene");
        SDL_SetCursor(cursors_default);
    }
}

static void create_back(void) {
    button_destroy(&palettes.back);
    palettes.back = (Button){0};

    SDL_Rect dimensions = {BUTTON_MARGIN, BACK_Y, BACK_WIDTH, BACK_HEIGHT};
    button_init(&palettes.back, palettes.renderer, palette, "Back", dimensions, back_on_click);
}

static void select_palette(size_t choice) {
    palette = choices[choice].palette;
    info("palette set to %s", choices[choice].name);
    create_back();
}

static int init_palettes(SDL_Renderer * renderer, const Palette * current, void * args) {
    (void)current;
    (void)args;

    for (size_t i = 0; i < CHOICES_COUNT; i++) button_destroy(&palettes.swatches[i]);
    button_destroy(&palettes.back);
    palettes = (Palettes){0};
    palettes.renderer = renderer;

    int rows = (int)(CHOICES_COUNT + COLUMNS - 1) / COLUMNS;
    int left = (WINDOW_WIDTH - COLUMNS * (SWATCH_WIDTH + SWATCH_GAP) + SWATCH_GAP) / 2;
    int top = (BACK_Y - rows * (SWATCH_HEIGHT + SWATCH_GAP) + SWATCH_GAP) / 2;
    for (size_t i = 0; i < CHOICES_COUNT; i++) {
        SDL_Rect dimensions = {
            left + (int)(i % COLUMNS) * (SWATCH_WIDTH + SWATCH_GAP),
            top + (int)(i / COLUMNS) * (SWATCH_HEIGHT + SWATCH_GAP),
            SWATCH_WIDTH,
            SWATCH_HEIGHT,
        };
        button_init(&palettes.swatches[i], renderer, choices[i].palette, choices[i].name, dimensions, NULL);
        palettes.buttons[i] = &palettes.swatches[i];
    }
    create_back();
    palettes.buttons[CHOICES_COUNT] = &palettes.back;
    return EXIT_SUCCESS;
}

static int event_handler(SDL_Event * event) {
    buttons_handle_event(palettes.buttons, BUTTONS_COUNT, event);

    if (event->type == SDL_MOUSEBUTTONUP && event->button.button == SDL_BUTTON_LEFT) {
        for (size_t i = 0; i < CHOICES_COUNT; i++) {
            if (button_contains(&palettes.swatches[i], event->button.x, event->button.y)) select_palette(i);
        }
    }
    return EXIT_SUCCESS;
}

static void render_ring(SDL_Renderer * renderer, const Button * swatch) {
    SDL_Rect ring = swatch->dimensions;
    for (int offset = RING_OFFSET; offset < RING_OFFSET + RING_THICKNESS; offset++) {
        ring.x = swatch->dimensions.x - offset;
        ring.y = swatch->dimensions.y - offset;
        ring.w = swatch->dimensions.w + 2 * offset;
        ring.h = swatch->dimensions.h + 2 * offset;
        render_rect(renderer, palette->c600, &ring, false);
    }
}

static int pre_render(SDL_Renderer * renderer) {
    for (size_t i = 0; i < BUTTONS_COUNT; i++) button_render(renderer, palettes.buttons[i]);
    for (size_t i = 0; i < CHOICES_COUNT; i++) {
        if (choices[i].palette == palette) render_ring(renderer, &palettes.swatches[i]);
    }
    return EXIT_SUCCESS;
}

static int post_render(float delta) {
    buttons_tick(palettes.buttons, BUTTONS_COUNT, delta);
    return EXIT_SUCCESS;
}

struct Scene palettes_scene = {
    .data = NULL,
    .event_handler = event_handler,
    .init = init_palettes,
    .pre_render = pre_render,
    .post_render = post_render
};
