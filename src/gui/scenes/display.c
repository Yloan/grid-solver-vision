#include "SDL_events.h"
#include "gui/animations.h"
#include "gui/button.h"
#include "gui/colors.h"
#include "gui/constants.h"
#include "gui/files_explorer.h"
#include "gui/fonts.h"
#include "gui/ocr.h"
#include "gui/renderers.h"
#include "gui/scenes.h"
#include "gui/utils.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define GRID_MARGIN 20
#define LETTER_SCALE 0.6f
#define LETTER_MIN_SIZE 8
#define LETTER_MAX_SIZE 32
#define GLYPHS_COUNT 27

#define WORDS_MARGIN 20
#define WORD_MIN_SIZE 10
#define WORD_MAX_SIZE 18
#define WORD_LINE_SPACING 1.6f
#define WORDS_COLUMN_GAP 24
#define NO_WORD SIZE_MAX

#define TINT_IN_MS 200
#define OUTLINE_THICKNESS 2
#define TINT_OUT_MS 150

#define BUTTON_MARGIN 20
#define HOME_WIDTH 100
#define HOME_HEIGHT 40
#define CONTENT_TOP (BUTTON_MARGIN + HOME_HEIGHT)
#define DOWNLOAD_WIDTH 120
#define DOWNLOAD_HEIGHT 40
#define SCREENSHOT_NAME "solution.png"

#define GRID_CREATION_TIME 300
#define LETTERS_CREATION_TIME 200
#define BACKGROUNDS_CREATION_TIME 200
#define OUTLINES_CREATION_TIME 300
#define HIGHLIGHTS_CREATION_START (GRID_CREATION_TIME + LETTERS_CREATION_TIME)
#define CREATION_TIME (HIGHLIGHTS_CREATION_START + OUTLINES_CREATION_TIME)

typedef struct Message {
    Text text;
    SDL_Rect pos;
} Message;

typedef struct Shades {
    SDL_Color off;
    SDL_Color on;
} Shades;

typedef struct Tint {
    bool on;
    SDL_Color color;
    Animation animation;
    ColorAnimation transition;
} Tint;

typedef struct Display {
    SDL_Renderer * renderer;
    Button home;
    Button download;
    bool download_requested;
    bool leaving;

    LetterGrid grid;
    WordList words;
    bool * selected;
    bool * highlighted;
    Tint * word_tints;
    Tint * outline_tints;
    Tint * cell_tints;
    Tint * cell_backgrounds;

    double dt;

    struct {
        size_t word;
        bool preview;
        bool solo;
    } hover;

    struct {
        SDL_Rect area;
        SDL_Rect bounds;
        int cell;
    } layout;

    TTF_Font * font;
    Text glyphs[GLYPHS_COUNT];
    SDL_Rect glyphs_size[GLYPHS_COUNT];

    struct {
        SDL_Rect area;
        SDL_Point origin;
        TTF_Font * font;
        Text * texts;
        SDL_Rect * pos;
    } list;

    Message grid_error;
    Message words_error;
} Display;

static Display display = {0};

static Button * const buttons[] = {&display.home, &display.download};
#define BUTTONS_COUNT (sizeof(buttons) / sizeof(buttons[0]))

static size_t glyph_index(char letter) {
    if (letter >= 'A' && letter <= 'Z') return (size_t)(letter - 'A');
    return GLYPHS_COUNT - 1;
}

static void destroy_message(Message * message) {
    if (message->text.texture) SDL_DestroyTexture(message->text.texture);
}

static void destroy_display(void) {
    for (size_t i = 0; i < GLYPHS_COUNT; i++) {
        if (display.glyphs[i].texture) SDL_DestroyTexture(display.glyphs[i].texture);
    }
    if (display.font) TTF_CloseFont(display.font);

    if (display.list.texts) {
        for (size_t i = 0; i < display.words.count; i++) {
            if (display.list.texts[i].texture) SDL_DestroyTexture(display.list.texts[i].texture);
        }
    }
    free(display.list.texts);
    free(display.list.pos);
    if (display.list.font) TTF_CloseFont(display.list.font);

    destroy_message(&display.grid_error);
    destroy_message(&display.words_error);
    button_destroy(&display.home);
    button_destroy(&display.download);
    free(display.selected);
    free(display.highlighted);
    free(display.word_tints);
    free(display.outline_tints);
    free(display.cell_tints);
    free(display.cell_backgrounds);
    free_letter_grid(&display.grid);
    free_word_list(&display.words);

    display = (Display){0};
}

static void create_message(SDL_Renderer * renderer, Message * message, char * content, SDL_Rect area) {
    create_text(renderer, &message->text, content, &message->pos, font_registry.inter_16, &palette_neutral.c700);
    message->pos.x = area.x + (area.w - message->pos.w) / 2;
    message->pos.y = area.y + (area.h - message->pos.h) / 2;
}

static void render_tinted(SDL_Renderer * renderer, Text * text, SDL_Rect * pos, SDL_Color color) {
    SDL_SetTextureColorMod(text->texture, color.r, color.g, color.b);
    render_texture(renderer, text->texture, pos);
}


static Shades background_shades(void) {
    SDL_Color transparent = palette->c100;
    transparent.a = 0;
    return (Shades){.off = transparent, .on = palette->c100};
}

static const Palette * const outline_palettes[] = {
    &palette_red, &palette_sky, &palette_amber, &palette_violet,
    &palette_emerald, &palette_pink, &palette_orange, &palette_teal,
    &palette_fuchsia, &palette_lime, &palette_indigo, &palette_rose,
    &palette_cyan, &palette_purple, &palette_green, &palette_blue,
};
#define OUTLINE_PALETTES_COUNT (sizeof(outline_palettes) / sizeof(outline_palettes[0]))
static Shades text_shades(size_t word) {
    SDL_Color color = outline_palettes[word % OUTLINE_PALETTES_COUNT]->c500;
    return (Shades){.off = palette_neutral.c900, .on = color};   
}

static Shades letter_shades(void) {
    return (Shades){.off = palette_neutral.c900, .on = palette->c500};
}

static Shades outline_shades(size_t word) {
    SDL_Color color = outline_palettes[word % OUTLINE_PALETTES_COUNT]->c500;
    SDL_Color transparent = color;
    transparent.a = 0;
    return (Shades){.off = transparent, .on = color};
}

static SDL_Color tint_target(bool on, Shades shades) {
    return on ? shades.on : shades.off;
}

static void tint_set(Tint * tint, bool on, Shades shades) {
    *tint = (Tint){.on = on, .color = tint_target(on, shades)};
}

static void tint_update(Tint * tint, bool on, Shades shades, float delta) {
    if (on != tint->on) {
        tint->on = on;
        tint->transition = (ColorAnimation){
            .start = tint->color,
            .target = tint_target(on, shades),
            .current = &tint->color,
            .type = {ANIM_EASE_IN, ANIM_EASE_IN, ANIM_EASE_IN, ANIM_EASE_IN},
        };
        tint->animation = (Animation){
            .duration = on ? TINT_IN_MS : TINT_OUT_MS,
            .exec = apply_color_animation,
            .data = &tint->transition,
            .enabled = true,
        };
        return;
    }

    if (!tint->animation.enabled || tint->animation.completed) {
        tint->color = tint_target(on, shades);
        return;
    }
    tint->animation.elapsed += delta;
    tint->animation.exec(&tint->animation);
}

static TTF_Font * open_font(int size, TTF_Font ** owned) {
    *owned = open_inter(size);
    if (*owned) return *owned;
    err("open_inter(%d) failed with error: %s", size, TTF_GetError());
    return font_registry.inter_16;
}

/* ----------- GRID ----------- */

static void compute_layout(void) {
    SDL_Rect area = display.layout.area;
    int cell_w = (area.w - 2 * GRID_MARGIN) / (int)display.grid.cols;
    int cell_h = (area.h - 2 * GRID_MARGIN) / (int)display.grid.rows;
    int cell = cell_w < cell_h ? cell_w : cell_h;
    if (cell < 1) cell = 1;

    display.layout.cell = cell;
    display.layout.bounds.w = cell * (int)display.grid.cols;
    display.layout.bounds.h = cell * (int)display.grid.rows;
    display.layout.bounds.x = area.x + (area.w - display.layout.bounds.w) / 2;
    display.layout.bounds.y = area.y + (area.h - display.layout.bounds.h) / 2;
}

static void create_glyphs(SDL_Renderer * renderer) {
    int size = (int)((float)display.layout.cell * LETTER_SCALE);
    if (size < LETTER_MIN_SIZE) size = LETTER_MIN_SIZE;
    if (size > LETTER_MAX_SIZE) size = LETTER_MAX_SIZE;

    TTF_Font * font = open_font(size, &display.font);
    for (size_t i = 0; i < GLYPHS_COUNT; i++) {
        char label[2] = {i + 1 < GLYPHS_COUNT ? (char)('A' + i) : UNKNOWN_LETTER, '\0'};
        create_text(renderer, &display.glyphs[i], label, &display.glyphs_size[i], font, &WHITE_COLOR);
    }
}

static void init_grid(SDL_Renderer * renderer) {
    if (!display.grid.letters || display.grid.rows == 0 || display.grid.cols == 0) {
        create_message(renderer, &display.grid_error, "No letters recognized", display.layout.area);
        return;
    }
    compute_layout();
    create_glyphs(renderer);

    size_t cells = display.grid.rows * display.grid.cols;
    display.highlighted = calloc(cells, sizeof(bool));
    display.cell_tints = calloc(cells, sizeof(Tint));
    display.cell_backgrounds = calloc(cells, sizeof(Tint));
    if (!display.highlighted || !display.cell_tints || !display.cell_backgrounds) {
        err("calloc (highlighted cells) failed");
        free(display.highlighted);
        free(display.cell_tints);
        free(display.cell_backgrounds);
        display.highlighted = NULL;
        display.cell_tints = NULL;
        display.cell_backgrounds = NULL;
    }
}

/* ----------- WORDS ----------- */

static size_t words_rows(size_t columns) {
    return (display.words.count + columns - 1) / columns;
}

/* mirrors the grid's top right corner across the middle of the window */
static SDL_Point words_origin(void) {
    SDL_Rect area = display.list.area;
    if (display.layout.cell == 0) return (SDL_Point){area.x + WORDS_MARGIN, area.y + WORDS_MARGIN};

    SDL_Rect b = display.layout.bounds;
    int gap = area.x - (b.x + b.w);
    return (SDL_Point){area.x + gap, b.y};
}

static int words_size(size_t columns) {
    SDL_Rect area = display.list.area;
    float available = (float)(area.y + area.h - WORDS_MARGIN - display.list.origin.y);
    return (int)(available / ((float)words_rows(columns) * WORD_LINE_SPACING));
}

static int compare_words(const void * a, const void * b) {
    return strcmp(((const Word *)a)->word, ((const Word *)b)->word);
}

static int column_width(size_t column, size_t rows) {
    int width = 0;
    for (size_t i = column * rows; i < (column + 1) * rows && i < display.words.count; i++) {
        if (display.list.pos[i].w > width) width = display.list.pos[i].w;
    }
    return width;
}

static void create_word_texts(SDL_Renderer * renderer, TTF_Font * font) {
    for (size_t i = 0; i < display.words.count; i++) {
        const char * word = display.words.words[i].word;
        size_t length = strlen(word);
        char * label = malloc(length + 1);
        if (!label) {
            err("malloc (word label) failed");
            continue;
        }

        for (size_t k = 0; k < length; k++) {
            label[k] = (char)(k == 0 ? toupper((unsigned char)word[k]) : tolower((unsigned char)word[k]));
        }
        label[length] = '\0';

        create_text(renderer, &display.list.texts[i], label, &display.list.pos[i], font, &WHITE_COLOR);
        free(label);
    }
}

static void init_words(SDL_Renderer * renderer) {
    size_t count = display.words.count;
    display.list.origin = words_origin();
    if (count == 0) {
        create_message(renderer, &display.words_error, "No words recognized", display.list.area);
        display.words_error.pos.x = display.list.origin.x;
        display.words_error.pos.y = display.list.origin.y;
        return;
    }

    qsort(display.words.words, count, sizeof(Word), compare_words);

    display.list.texts = calloc(count, sizeof(Text));
    display.list.pos = calloc(count, sizeof(SDL_Rect));
    display.selected = malloc(count * sizeof(bool));
    display.word_tints = calloc(count, sizeof(Tint));
    display.outline_tints = calloc(count, sizeof(Tint));
    if (!display.list.texts || !display.list.pos || !display.selected || !display.word_tints || !display.outline_tints) {
        err("calloc (word list) failed");
        free(display.list.texts);
        free(display.list.pos);
        free(display.selected);
        free(display.word_tints);
        free(display.outline_tints);
        display.list.texts = NULL;
        display.list.pos = NULL;
        display.selected = NULL;
        display.word_tints = NULL;
        display.outline_tints = NULL;
        return;
    }
    for (size_t i = 0; i < count; i++) display.selected[i] = true;

    size_t columns = 1;
    int size = words_size(columns);
    while (size < WORD_MIN_SIZE && columns < count) size = words_size(++columns);
    if (size < WORD_MIN_SIZE) size = WORD_MIN_SIZE;
    if (size > WORD_MAX_SIZE) size = WORD_MAX_SIZE;

    create_word_texts(renderer, open_font(size, &display.list.font));

    size_t rows = words_rows(columns);
    int line = (int)((float)size * WORD_LINE_SPACING);

    int x = display.list.origin.x;
    for (size_t c = 0; c < columns; c++) {
        for (size_t r = 0; r < rows && c * rows + r < count; r++) {
            SDL_Rect * pos = &display.list.pos[c * rows + r];
            pos->x = x;
            pos->y = display.list.origin.y + (int)r * line;
        }
        x += column_width(c, rows) + WORDS_COLUMN_GAP;
    }
}

/* ----------- SCENE ----------- */

static float creation_progress(float start, float duration) {
    return linear(0, 1, (float)display.dt - start, duration);
}

static SDL_Rect grow_rect(SDL_Rect rect, float progress) {
    int w = (int)((float)rect.w * progress);
    int h = (int)((float)rect.h * progress);
    return (SDL_Rect){rect.x + (rect.w - w) / 2, rect.y + (rect.h - h) / 2, w, h};
}

static void render_grid_lines(SDL_Renderer * renderer) {
    SDL_Rect b = display.layout.bounds;
    int cell = display.layout.cell;

    SDL_SetRenderDrawColorColor(renderer, palette_neutral.c400);
    for (size_t row = 0; row <= display.grid.rows; row++) {
        int y = b.y + (int)row * cell;
        int w = linear(0, b.w, display.dt, GRID_CREATION_TIME + (row * 0.1));
        SDL_RenderDrawLine(renderer, b.x, y, b.x + w, y);
    }
    for (size_t col = 0; col <= display.grid.cols; col++) {
        int x = b.x + (int)col * cell;
        int h = linear(0, b.h, display.dt, GRID_CREATION_TIME + (col * 0.1));
        SDL_RenderDrawLine(renderer, x, b.y, x, b.y + h);
    }
}

static bool is_selected(size_t word) {
    if (display.hover.solo) return word == display.hover.word;
    return display.selected[word] || (display.hover.preview && display.hover.word == word);
}

static long step(size_t from, size_t to) {
    return (to > from) - (to < from);
}

static void highlight_word(const Word * word) {
    long dx = step(word->x0, word->x1);
    long dy = step(word->y0, word->y1);
    long x = (long)word->x0;
    long y = (long)word->y0;
    long cols = (long)display.grid.cols;
    long rows = (long)display.grid.rows;

    for (;;) {
        if (x < 0 || y < 0 || x >= cols || y >= rows) return;
        display.highlighted[y * cols + x] = true;
        if (x == (long)word->x1 && y == (long)word->y1) return;
        x += dx;
        y += dy;
    }
}

static void refresh_highlighted(void) {
    if (!display.highlighted) return;
    memset(display.highlighted, 0, display.grid.rows * display.grid.cols * sizeof(bool));
    if (!display.selected) return;

    for (size_t i = 0; i < display.words.count; i++) {
        const Word * word = &display.words.words[i];
        if (is_selected(i) && word->x0 != WORD_NOT_FOUND) highlight_word(word);
    }
}

static void render_cell_backgrounds(SDL_Renderer * renderer) {
    if (!display.cell_backgrounds) return;
    SDL_Rect b = display.layout.bounds;
    int cell = display.layout.cell;
    float progress = creation_progress(HIGHLIGHTS_CREATION_START, BACKGROUNDS_CREATION_TIME);

    SDL_BlendMode blend;
    SDL_GetRenderDrawBlendMode(renderer, &blend);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (size_t row = 0; row < display.grid.rows; row++) {
        for (size_t col = 0; col < display.grid.cols; col++) {
            SDL_Color color = display.cell_backgrounds[row * display.grid.cols + col].color;
            if (color.a == 0) continue;

            SDL_Rect rect = grow_rect((SDL_Rect){b.x + (int)col * cell, b.y + (int)row * cell, cell, cell}, progress);
            SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
            SDL_RenderFillRect(renderer, &rect);
        }
    }
    SDL_SetRenderDrawBlendMode(renderer, blend);
}

static SDL_Rect outline_rect(size_t col0, size_t row0, size_t col1, size_t row1) {
    SDL_Rect b = display.layout.bounds;
    int cell = display.layout.cell;
    int left = (int)(col0 < col1 ? col0 : col1);
    int top = (int)(row0 < row1 ? row0 : row1);
    int right = (int)(col0 < col1 ? col1 : col0);
    int bottom = (int)(row0 < row1 ? row1 : row0);

    /* starts right inside the grid lines */
    return (SDL_Rect){
        b.x + left * cell + 1,
        b.y + top * cell + 1,
        (right - left + 1) * cell - 1,
        (bottom - top + 1) * cell - 1,
    };
}

static void draw_outline(SDL_Renderer * renderer, SDL_Rect rect) {
    for (int i = 0; i < OUTLINE_THICKNESS && rect.w > 0 && rect.h > 0; i++) {
        SDL_RenderDrawRect(renderer, &rect);
        rect = (SDL_Rect){rect.x + 1, rect.y + 1, rect.w - 2, rect.h - 2};
    }
}

static void render_word_outline(SDL_Renderer * renderer, const Word * word) {
    if (word->x0 >= display.grid.cols || word->x1 >= display.grid.cols ||
        word->y0 >= display.grid.rows || word->y1 >= display.grid.rows) return;

    if (word->x0 == word->x1 || word->y0 == word->y1) {
        SDL_Rect rect = outline_rect(word->x0, word->y0, word->x1, word->y1);
        float progress = creation_progress(HIGHLIGHTS_CREATION_START, OUTLINES_CREATION_TIME);
        if (word->y0 == word->y1) {
            int w = (int)((float)rect.w * progress);
            if (word->x1 < word->x0) rect.x += rect.w - w;
            rect.w = w;
        } else {
            int h = (int)((float)rect.h * progress);
            if (word->y1 < word->y0) rect.y += rect.h - h;
            rect.h = h;
        }
        draw_outline(renderer, rect);
        return;
    }

    long dx = step(word->x0, word->x1);
    long dy = step(word->y0, word->y1);
    long x = (long)word->x0;
    long y = (long)word->y0;
    long cells = ((long)word->x1 - x) * dx + 1;
    float duration = (float)OUTLINES_CREATION_TIME / (float)cells;
    for (float start = HIGHLIGHTS_CREATION_START;; start += duration) {
        SDL_Rect rect = outline_rect((size_t)x, (size_t)y, (size_t)x, (size_t)y);
        draw_outline(renderer, grow_rect(rect, creation_progress(start, duration)));
        if (x == (long)word->x1 || y == (long)word->y1) return;
        x += dx;
        y += dy;
    }
}

static void render_outlines(SDL_Renderer * renderer) {
    if (!display.outline_tints) return;

    SDL_BlendMode blend;
    SDL_GetRenderDrawBlendMode(renderer, &blend);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (size_t i = 0; i < display.words.count; i++) {
        const Word * word = &display.words.words[i];
        SDL_Color color = display.outline_tints[i].color;
        if (word->x0 == WORD_NOT_FOUND || color.a == 0) continue;

        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        render_word_outline(renderer, word);
    }
    SDL_SetRenderDrawBlendMode(renderer, blend);
}

/* the letter appears once the grid lines have reached its cell */
static float letter_progress(size_t row, size_t col) {
    float reached = fmaxf((float)(row + 1) / (float)display.grid.rows, (float)(col + 1) / (float)display.grid.cols);
    return creation_progress(reached * GRID_CREATION_TIME, LETTERS_CREATION_TIME);
}

static void render_letters(SDL_Renderer * renderer) {
    SDL_Rect b = display.layout.bounds;
    int cell = display.layout.cell;

    for (size_t row = 0; row < display.grid.rows; row++) {
        for (size_t col = 0; col < display.grid.cols; col++) {
            size_t index = row * display.grid.cols + col;
            size_t glyph = glyph_index(display.grid.letters[index]);
            SDL_Color color = display.cell_tints ? display.cell_tints[index].color : palette_neutral.c900;

            SDL_Rect pos = display.glyphs_size[glyph];
            pos.x = b.x + (int)col * cell + (cell - pos.w) / 2;
            pos.y = b.y + (int)row * cell + (cell - pos.h) / 2;
            pos = grow_rect(pos, letter_progress(row, col));
            if (pos.w > 0 && pos.h > 0) render_tinted(renderer, &display.glyphs[glyph], &pos, color);
        }
    }
}

static void render_words(SDL_Renderer * renderer) {
    if (!display.list.texts) return;
    for (size_t i = 0; i < display.words.count; i++) {
        render_tinted(renderer, &display.list.texts[i], &display.list.pos[i], display.word_tints[i].color);
    }
}

static void render_content(SDL_Renderer * renderer) {
    if (display.grid_error.text.texture) {
        render_text(renderer, &display.grid_error.text, &display.grid_error.pos, palette_neutral.c700);
    } else {
        render_cell_backgrounds(renderer);
        render_grid_lines(renderer);
        render_outlines(renderer);
        render_letters(renderer);
    }

    if (display.words_error.text.texture) {
        render_text(renderer, &display.words_error.text, &display.words_error.pos, palette_neutral.c700);
    } else {
        render_words(renderer);
    }
}

static int pre_render(SDL_Renderer * renderer) {
    render_content(renderer);
    for (size_t i = 0; i < BUTTONS_COUNT; i++) {
        button_render(renderer, buttons[i]);
    }
    return EXIT_SUCCESS;
}

/* ----------- DOWNLOAD ----------- */

static SDL_Surface * capture_content(SDL_Renderer * renderer) {
    int w = (int)((float)WINDOW_WIDTH * RENDER_SCALE);
    int h = (int)((float)WINDOW_HEIGHT * RENDER_SCALE);

    SDL_Texture * target = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
    if (!target) {
        err("create_texture (capture) failed with error: %s", SDL_GetError());
        return NULL;
    }
    SDL_Surface * capture = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!capture) {
        err("create_surface (capture) failed with error: %s", SDL_GetError());
        SDL_DestroyTexture(target);
        return NULL;
    }

    SDL_Texture * previous = SDL_GetRenderTarget(renderer);
    int status = SDL_SetRenderTarget(renderer, target);
    if (status == 0) {
        SDL_RenderSetScale(renderer, RENDER_SCALE, RENDER_SCALE);
        SDL_SetRenderDrawColorColor(renderer, palette_neutral.c50);
        SDL_RenderClear(renderer);
        render_content(renderer);
        SDL_RenderSetScale(renderer, 1.0f, 1.0f);
        status = SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_RGBA32, capture->pixels, capture->pitch);
        SDL_SetRenderTarget(renderer, previous);
    }
    SDL_DestroyTexture(target);

    if (status != 0) {
        err("capture failed with error: %s", SDL_GetError());
        SDL_FreeSurface(capture);
        return NULL;
    }
    return capture;
}

static void save_screenshot(void) {
    SDL_Surface * capture = capture_content(display.renderer);
    if (!capture) return;

    char * path = get_output_file(SCREENSHOT_NAME);
    if (path) {
        if (IMG_SavePNG(capture, path) != 0) {
            err("img_save_png %s failed with error: %s", path, IMG_GetError());
        } else {
            info("saved the screenshot to %s", path);
        }
        free(path);
    }
    SDL_FreeSurface(capture);
}

static void download_on_click(void) {
    display.download_requested = true;
}

static void home_on_click(void) {
    if (set_next_scene(&home_scene, NULL)) {
        info("going back to home_scene");
        SDL_SetCursor(cursors_default);
        display.leaving = true;
    }
}

static size_t word_at(int x, int y) {
    if (!display.list.texts) return NO_WORD;
    SDL_Point point = {x, y};
    for (size_t i = 0; i < display.words.count; i++) {
        if (SDL_PointInRect(&point, &display.list.pos[i])) return i;
    }
    return NO_WORD;
}

static void set_hover(size_t word) {
    if (word == display.hover.word) return;
    display.hover.word = word;
    display.hover.preview = word != NO_WORD && !display.selected[word];
    display.hover.solo = word != NO_WORD && display.selected[word];
}

static int event_handler(SDL_Event * event) {
    if (buttons_handle_event(buttons, BUTTONS_COUNT, event)) {
        set_hover(NO_WORD);
        return EXIT_SUCCESS;
    }

    if (event->type == SDL_MOUSEMOTION) {
        set_hover(word_at(event->motion.x, event->motion.y));
        if (display.hover.word != NO_WORD) SDL_SetCursor(cursor_pointer);
    }

    if (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_LEAVE) {
        set_hover(NO_WORD);
    }

    if (event->type == SDL_MOUSEBUTTONUP && event->button.button == SDL_BUTTON_LEFT) {
        size_t word = word_at(event->button.x, event->button.y);
        if (word != NO_WORD) {
            display.selected[word] = !display.selected[word];
            display.hover.word = word;
            display.hover.preview = false;
            display.hover.solo = false;
        }
    }
    return EXIT_SUCCESS;
}

static void init_tints(void) {
    refresh_highlighted();
    if (display.cell_tints) {
        for (size_t i = 0; i < display.grid.rows * display.grid.cols; i++) {
            tint_set(&display.cell_tints[i], display.highlighted[i], letter_shades());
            tint_set(&display.cell_backgrounds[i], display.highlighted[i], background_shades());
        }
    }
    if (display.word_tints) {
        for (size_t i = 0; i < display.words.count; i++) {
            tint_set(&display.word_tints[i], is_selected(i), text_shades(i));
            tint_set(&display.outline_tints[i], is_selected(i), outline_shades(i));
        }
    }
}

static int init_display(SDL_Renderer * renderer, const Palette * palette, void * args) {
    destroy_display();
    display.renderer = renderer;

    display.dt = 0;
    
    OcrResult * result = args;
    display.grid = result->grid;
    display.words = result->words;
    *result = (OcrResult){0};

    display.hover.word = NO_WORD;
    display.layout.area = (SDL_Rect){0, CONTENT_TOP, WINDOW_WIDTH / 2, WINDOW_HEIGHT - CONTENT_TOP};
    display.list.area = (SDL_Rect){WINDOW_WIDTH / 2, CONTENT_TOP, WINDOW_WIDTH - WINDOW_WIDTH / 2, WINDOW_HEIGHT - CONTENT_TOP};

    SDL_Rect home = {BUTTON_MARGIN, BUTTON_MARGIN, HOME_WIDTH, HOME_HEIGHT};
    button_init(&display.home, renderer, palette, "Home", home, home_on_click);

    SDL_Rect download = {
        WINDOW_WIDTH - BUTTON_MARGIN - DOWNLOAD_WIDTH,
        BUTTON_MARGIN,
        DOWNLOAD_WIDTH,
        DOWNLOAD_HEIGHT,
    };
    button_init(&display.download, renderer, palette, "Download", download, download_on_click);

    init_grid(renderer);
    init_words(renderer);
    init_tints();

    bool animated = !display.grid_error.text.texture;
    for (size_t i = 0; i < BUTTONS_COUNT; i++) buttons[i]->visible = !animated;
    return EXIT_SUCCESS;
}

static void show_buttons(void) {
    for (size_t i = 0; i < BUTTONS_COUNT; i++) buttons[i]->visible = true;

    int window_x, window_y;
    float x, y;
    SDL_GetMouseState(&window_x, &window_y);
    SDL_RenderWindowToLogical(display.renderer, window_x, window_y, &x, &y);
    if (SDL_GetMouseFocus() && display.hover.word == NO_WORD) buttons_hover(buttons, BUTTONS_COUNT, (int)x, (int)y);
}

static int post_render(float delta) {
    if (display.leaving) {
        destroy_display();
        return EXIT_SUCCESS;
    }

    buttons_tick(buttons, BUTTONS_COUNT, delta);
    if (display.download_requested) {
        display.download_requested = false;
        save_screenshot();
    }

    refresh_highlighted();
    if (display.cell_tints) {
        for (size_t i = 0; i < display.grid.rows * display.grid.cols; i++) {
            tint_update(&display.cell_tints[i], display.highlighted[i], letter_shades(), delta);
            tint_update(&display.cell_backgrounds[i], display.highlighted[i], background_shades(), delta);
        }
    }
    if (display.word_tints) {
        for (size_t i = 0; i < display.words.count; i++) {
            tint_update(&display.word_tints[i], is_selected(i), text_shades(i), delta);
            tint_update(&display.outline_tints[i], is_selected(i), outline_shades(i), delta);
        }
    }
    display.dt += delta;
    if (!display.home.visible && display.dt >= CREATION_TIME) show_buttons();
    return EXIT_SUCCESS;
}

struct Scene display_scene = {
    .data = NULL,
    .event_handler = event_handler,
    .init = init_display,
    .pre_render = pre_render,
    .post_render = post_render
};
