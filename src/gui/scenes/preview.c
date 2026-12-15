#include "SDL_image.h"
#include "SDL_rect.h"
#include "SDL_render.h"
#include "SDL_stdinc.h"
#include "SDL_surface.h"
#include "gui/animations.h"
#include "gui/button.h"
#include "gui/colors.h"
#include "gui/constants.h"
#include "gui/fonts.h"
#include "gui/ocr.h"
#include "gui/renderers.h"
#include "gui/scenes.h"
#include "gui/utils.h"
#include "images.h"
#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BUTTON_MARGIN 20
#define BUTTON_HEIGHT 40
#define BUTTONS_Y (WINDOW_HEIGHT - BUTTON_HEIGHT - BUTTON_MARGIN)
#define ROTATE_BUTTON_SIZE BUTTON_HEIGHT
#define ANGLE_LABEL_WIDTH 80

#define IMAGE_MAX_HEIGHT (BUTTONS_Y - 2 * BUTTON_MARGIN)

// processing processing. processing.. processing...
#define PROCESSING_FRAMES 4
#define PROCESSING_FRAME_MS 400.0f

typedef enum Stage {
    STAGE_PREPROCESS,
    STAGE_RECOGNITION
} Stage;

typedef struct Preview {
    SDL_Renderer * renderer;
    char * path;

    struct {
        SDL_Rect dimensions;
        SDL_Color color;

        bool visible;

        struct {
            SDL_Rect dimensions;

            SDL_Texture * texture;
        } image;

        Button back;
        Button preprocess;
        Button next;
        Button rotate_minus;
        Button rotate_plus;
    } container;

    struct {
        bool visible;
        bool dirty;
        int angle;
        Text label;
        SDL_Rect label_pos;
    } rotation;

    Pipeline pipeline;
    OcrResult ocr;

    struct {
        bool running;
        Stage stage;
        SDL_Thread * thread;
        SDL_atomic_t done;
        bool success;
        int angle;

        Text frames[PROCESSING_FRAMES];
        SDL_Rect frames_pos[PROCESSING_FRAMES];
        size_t frame;
        float elapsed;
    } processing;

    SDL_Point mouse;

    bool leaving;
} Preview;

static Preview preview = {0};

static Button * const buttons[] = {
    &preview.container.back, &preview.container.preprocess, &preview.container.next,
    &preview.container.rotate_minus, &preview.container.rotate_plus,
};
#define BUTTONS_COUNT (sizeof(buttons) / sizeof(buttons[0]))

/* ----------- BUTTONS ----------- */

static void refresh_hover(void) {
    buttons_hover(buttons, BUTTONS_COUNT, preview.mouse.x, preview.mouse.y);
}

static void buttons_set_enabled(bool enabled) {
    for (size_t i = 0; i < BUTTONS_COUNT; i++) {
        buttons[i]->enabled = enabled;
    }
    refresh_hover();
}

/* ----------- IMAGE ----------- */

static int set_image(SDL_Surface * surface) {
    SDL_Texture * texture = SDL_CreateTextureFromSurface(preview.renderer, surface);
    SDL_ExitOn(texture, NULL, "create_texture (preview image)");

    if (preview.container.image.texture) {
        SDL_DestroyTexture(preview.container.image.texture);
    }
    preview.container.image.texture = texture;

    SDL_Rect * dimensions = &preview.container.image.dimensions;
    if (surface->w > surface->h) {
        dimensions->w = 500;
        dimensions->h = surface->h * 500 / surface->w;
    } else {
        dimensions->h = 280;
        dimensions->w = surface->w * 280 / surface->h;
    }
    if (dimensions->h > IMAGE_MAX_HEIGHT) {
        dimensions->w = dimensions->w * IMAGE_MAX_HEIGHT / dimensions->h;
        dimensions->h = IMAGE_MAX_HEIGHT;
    }

    center_rect(dimensions, WINDOW_WIDTH, BUTTONS_Y);
    return EXIT_SUCCESS;
}

/* ----------- ROTATION ----------- */

static int normalize_angle(int angle) {
    angle %= 360;
    if (angle > 180) angle -= 360;
    if (angle <= -180) angle += 360;
    return angle;
}

static void destroy_angle_label(void) {
    if (preview.rotation.label.texture) {
        SDL_DestroyTexture(preview.rotation.label.texture);
        preview.rotation.label.texture = NULL;
    }
}

static void set_angle(int angle) {
    preview.rotation.angle = normalize_angle(angle);
    preview.rotation.dirty = true;

    char label[16];
    snprintf(label, sizeof(label), "%d\xb0", preview.rotation.angle);
    destroy_angle_label();
    create_text(preview.renderer, &preview.rotation.label, label, &preview.rotation.label_pos,
                font_registry.inter_16, &palette_neutral.c900);
    preview.rotation.label_pos.x = (WINDOW_WIDTH - preview.rotation.label_pos.w) / 2;
    preview.rotation.label_pos.y = BUTTONS_Y + (BUTTON_HEIGHT - preview.rotation.label_pos.h) / 2;
}

static void refresh_rotation(void) {
    if (!preview.rotation.dirty || !preview.pipeline.image) return;
    preview.rotation.dirty = false;

    SDL_Surface * rotated = SDL_DuplicateSurface(preview.pipeline.image);
    if (!rotated || rotate_surface(&rotated, preview.rotation.angle) != STATUS_OK) {
        err("rotation by %d degrees failed", preview.rotation.angle);
        SDL_FreeSurface(rotated);
        return;
    }
    set_image(rotated);
    SDL_FreeSurface(rotated);
}

static void rotate_minus_on_click(void) {
    set_angle(preview.rotation.angle - 1);
}

static void rotate_plus_on_click(void) {
    set_angle(preview.rotation.angle + 1);
}

static void destroy_preview(void) {
    if (preview.container.image.texture) {
        SDL_DestroyTexture(preview.container.image.texture);
        preview.container.image.texture = NULL;
    }
    destroy_angle_label();
    for (size_t i = 0; i < BUTTONS_COUNT; i++) {
        button_destroy(buttons[i]);
    }

    for (size_t i = 0; i < PROCESSING_FRAMES; i++) {
        if (preview.processing.frames[i].texture) {
            SDL_DestroyTexture(preview.processing.frames[i].texture);
            preview.processing.frames[i].texture = NULL;
        }
    }

    pipeline_free(&preview.pipeline);
    free_ocr_result(&preview.ocr);

    free(preview.path);
    preview.path = NULL;
}

/* ----------- EVENTS ----------- */

static void back_on_click(void) {
    if (set_next_scene(&home_scene, NULL)) {
        info("going back to home_scene");
        SDL_SetCursor(cursors_default);
        preview.leaving = true;
    }
}

static void go_to_display(void) {
    if (set_next_scene(&display_scene, &preview.ocr)) {
        info("handing off to display_scene");
        SDL_SetCursor(cursors_default);
        preview.leaving = true;
    }
}

static void log_words(const OcrResult * ocr) {
    info("recognized %zu words", ocr->words.count);
    for (size_t i = 0; i < ocr->words.count; i++) {
        Word * word = &ocr->words.words[i];
        if (word->x0 == WORD_NOT_FOUND) {
            info("  %s: not found", word->word);
        } else {
            info("  %s: (%zu,%zu)(%zu,%zu)", word->word, word->x0, word->y0, word->x1, word->y1);
        }
    }
}

static int preprocess_thread(void * data) {
    (void)data;
    preview.processing.success = pipeline_preprocess(&preview.pipeline, preview.path);
    SDL_AtomicSet(&preview.processing.done, 1);
    return 0;
}

static int recognition_thread(void * data) {
    (void)data;
    Pipeline * pipeline = &preview.pipeline;
    OcrResult * ocr = &preview.ocr;

    bool success = pipeline_export(pipeline, preview.processing.angle);
    if (success) {
        free_ocr_result(ocr);
        if (recognize(pipeline->paths.letters_dir, pipeline->paths.words_dir, OCR_MODEL_PATH, ocr) == 0) {
            info("recognized a %zux%zu grid: %s", ocr->grid.rows, ocr->grid.cols, ocr->grid.letters);
            solve_words(ocr);
            log_words(ocr);
        } else {
            err("letters recognition failed (cells in %s)", pipeline->paths.letters_dir);
        }
    }

    preview.processing.success = success;
    SDL_AtomicSet(&preview.processing.done, 1);
    return 0;
}

static void start_processing(Stage stage, SDL_ThreadFunction function, const char * name) {
    if (preview.processing.running) return;

    preview.processing.stage = stage;
    preview.processing.success = false;
    SDL_AtomicSet(&preview.processing.done, 0);

    preview.processing.thread = SDL_CreateThread(function, name, NULL);
    if (!preview.processing.thread) {
        err("create_thread (%s) failed with error: %s", name, SDL_GetError());
        return;
    }

    preview.processing.running = true;
    preview.processing.frame = 0;
    preview.processing.elapsed = 0;

    buttons_set_enabled(false);
}

static void preprocess_on_click(void) {
    info("pre-processing %s", preview.path);
    start_processing(STAGE_PREPROCESS, preprocess_thread, "preprocess");
}

static void next_on_click(void) {
    preview.processing.angle = preview.rotation.angle;
    info("pre-processing validated with a rotation of %d degrees, exporting the grid and the words",
         preview.processing.angle);
    start_processing(STAGE_RECOGNITION, recognition_thread, "recognition");
}

static void preprocess_done(bool success) {
    if (!success) {
        err("pre-processing failed");
        return;
    }
    info("pre-processing done (detected skew: %d degrees), waiting for validation", preview.pipeline.detected_angle);
    set_angle(preview.pipeline.detected_angle);
    preview.rotation.visible = true;
    preview.container.preprocess.visible = false;
    preview.container.next.visible = true;
    preview.container.rotate_minus.visible = true;
    preview.container.rotate_plus.visible = true;
}

static void recognition_done(bool success) {
    if (!success) {
        err("grid and words export failed");
        return;
    }
    go_to_display();
}

static void processing_tick(float delta) {
    if (!preview.processing.running) return;

    preview.processing.elapsed += delta;
    preview.processing.frame = (size_t)(preview.processing.elapsed / PROCESSING_FRAME_MS) % PROCESSING_FRAMES;

    if (!SDL_AtomicGet(&preview.processing.done)) return;

    SDL_WaitThread(preview.processing.thread, NULL);
    preview.processing.thread = NULL;
    preview.processing.running = false;
    buttons_set_enabled(true);

    if (preview.processing.stage == STAGE_PREPROCESS) {
        preprocess_done(preview.processing.success);
    } else {
        recognition_done(preview.processing.success);
    }
}

static Button * processing_button(void) {
    return preview.processing.stage == STAGE_PREPROCESS ? &preview.container.preprocess : &preview.container.next;
}

static void render_button(SDL_Renderer * renderer, Button * button) {
    if (preview.processing.running && button == processing_button()) {
        size_t frame = preview.processing.frame;
        button_render_label(renderer, button, &preview.processing.frames[frame], &preview.processing.frames_pos[frame]);
    } else {
        button_render(renderer, button);
    }
}

static void init_processing_frames(SDL_Renderer * renderer) {
    Button * button = &preview.container.preprocess;

    for (size_t i = 0; i < PROCESSING_FRAMES; i++) {
        char label[32];
        snprintf(label, sizeof(label), "Processing%.*s", (int)i, "...");
        create_text(renderer, &preview.processing.frames[i], label, &preview.processing.frames_pos[i],
                    font_registry.inter_16, &button->text.color);
    }

    int x = button->dimensions.x + (button->dimensions.w - preview.processing.frames_pos[PROCESSING_FRAMES - 1].w) / 2;
    for (size_t i = 0; i < PROCESSING_FRAMES; i++) {
        preview.processing.frames_pos[i].x = x;
        preview.processing.frames_pos[i].y = button->dimensions.y + (button->dimensions.h - preview.processing.frames_pos[i].h) / 2;
    }
}

static int init_preview(SDL_Renderer * renderer, const Palette * palette, void * args) {
    preview = (Preview){0};
    preview.renderer = renderer;

    preview.path = strdup(args);
    if (!preview.path) {
        perror("strdup");
        exit(1);
    }

    SDL_Rect back_dimensions = {.w = 100, .h = BUTTON_HEIGHT};
    back_dimensions.x = BUTTON_MARGIN;
    back_dimensions.y = BUTTONS_Y;
    button_init(&preview.container.back, renderer, palette, "Back", back_dimensions, back_on_click);

    SDL_Rect preprocess_dimensions = {.w = 120, .h = BUTTON_HEIGHT};
    preprocess_dimensions.x = WINDOW_WIDTH - preprocess_dimensions.w - BUTTON_MARGIN;
    preprocess_dimensions.y = BUTTONS_Y;
    button_init(&preview.container.preprocess, renderer, palette, "Pre-process", preprocess_dimensions, preprocess_on_click);
    init_processing_frames(renderer);

    button_init(&preview.container.next, renderer, palette, "Next", preprocess_dimensions, next_on_click);
    preview.container.next.visible = false;

    SDL_Rect minus_dimensions = {.w = ROTATE_BUTTON_SIZE, .h = ROTATE_BUTTON_SIZE, .y = BUTTONS_Y};
    minus_dimensions.x = (WINDOW_WIDTH - ANGLE_LABEL_WIDTH) / 2 - ROTATE_BUTTON_SIZE;
    button_init(&preview.container.rotate_minus, renderer, palette, "-", minus_dimensions, rotate_minus_on_click);
    preview.container.rotate_minus.visible = false;

    SDL_Rect plus_dimensions = minus_dimensions;
    plus_dimensions.x = (WINDOW_WIDTH + ANGLE_LABEL_WIDTH) / 2;
    button_init(&preview.container.rotate_plus, renderer, palette, "+", plus_dimensions, rotate_plus_on_click);
    preview.container.rotate_plus.visible = false;

    SDL_Surface *image = IMG_Load(preview.path);
    SDL_ExitOn(image, NULL, "img_load");

    set_image(image);
    SDL_FreeSurface(image);

    return EXIT_SUCCESS;
}

static int event_handler(SDL_Event * event) {
    if (event->type == SDL_MOUSEMOTION) {
        preview.mouse.x = event->motion.x;
        preview.mouse.y = event->motion.y;
    }
    if (event->type == SDL_MOUSEBUTTONUP) {
        preview.mouse.x = event->button.x;
        preview.mouse.y = event->button.y;
    }

    buttons_handle_event(buttons, BUTTONS_COUNT, event);
    return EXIT_SUCCESS;
}

static int post_render(float delta) {
    buttons_tick(buttons, BUTTONS_COUNT, delta);
    processing_tick(delta);
    refresh_rotation();

    if (preview.leaving) {
        destroy_preview();
        preview.leaving = false;
    }
    return EXIT_SUCCESS;
}

static int pre_render(SDL_Renderer * renderer) {
    render_texture(renderer, preview.container.image.texture, &preview.container.image.dimensions);

    for (size_t i = 0; i < BUTTONS_COUNT; i++) {
        render_button(renderer, buttons[i]);
    }
    if (preview.rotation.visible) {
        render_text(renderer, &preview.rotation.label, &preview.rotation.label_pos, palette_neutral.c900);
    }
    return EXIT_SUCCESS;
}

struct Scene preview_scene = {
    .data = NULL,
    .event_handler = event_handler,
    .init = init_preview,
    .pre_render = pre_render,
    .post_render = post_render
};
