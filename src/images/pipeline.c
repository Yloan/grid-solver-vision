#include "images.h"
#include "binary.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <dirent.h>
#include <err.h>
#include <stdbool.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define OUT_DIR "out"
#define DESKEW_MAX_ANGLE 45
#define DESKEW_SIZE 400
#define DESKEW_THRESHOLD 128

static int make_dir(const char *path) {
    if (mkdir(path, 0755) != 0 && errno != EEXIST) {
        warn("mkdir %s", path);
        return -1;
    }
    return 0;
}


static void clear_cells(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;

    struct dirent *entry;
    char file[PIPELINE_PATH_MAX * 2];
    while ((entry = readdir(d)) != NULL) {
        size_t row, col;
        int end = 0;
        if (sscanf(entry->d_name, "cell[%zu][%zu].png%n", &row, &col, &end) == 2 &&
            end > 0 && entry->d_name[end] == '\0') {
            snprintf(file, sizeof(file), "%s/%s", dir, entry->d_name);
            if (unlink(file) != 0) warn("unlink %s", file);
        }
    }
    closedir(d);
}

static bool is_numbered(const char *name, const char *format) {
    size_t index;
    int end = 0;
    return sscanf(name, format, &index, &end) == 1 && end > 0 && name[end] == '\0';
}

static void clear_words(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;

    struct dirent *entry;
    char word_dir[PIPELINE_PATH_MAX * 2];
    char file[PIPELINE_PATH_MAX * 3];
    while ((entry = readdir(d)) != NULL) {
        if (!is_numbered(entry->d_name, "word_%zu%n")) continue;
        snprintf(word_dir, sizeof(word_dir), "%s/%s", dir, entry->d_name);

        DIR *w = opendir(word_dir);
        if (!w) continue;
        struct dirent *letter;
        while ((letter = readdir(w)) != NULL) {
            if (!is_numbered(letter->d_name, "letter_%zu.png%n")) continue;
            snprintf(file, sizeof(file), "%s/%s", word_dir, letter->d_name);
            if (unlink(file) != 0) warn("unlink %s", file);
        }
        closedir(w);
        if (rmdir(word_dir) != 0) warn("rmdir %s", word_dir);
    }
    closedir(d);
}

static int prepare_outputs(const char *path, Pipeline *pipeline) {
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;

    const char *dot = strrchr(base, '.');
    if (!dot || dot == base || strlen(dot + 1) >= sizeof(pipeline->extention)) {
        warnx("no supported extension in '%s'", path);
        return -1;
    }
    const char *extention = dot + 1;
    snprintf(pipeline->extention, sizeof(pipeline->extention), "%s", extention);
    int stem_len = (int)(dot - base);

    PipelinePaths *paths = &pipeline->paths;
    snprintf(paths->base_dir, sizeof(paths->base_dir), "%s/%.*s", OUT_DIR, stem_len, base);
    snprintf(paths->grayscale, PIPELINE_PATH_MAX, "%s/grayscale.%s", paths->base_dir, extention);
    snprintf(paths->contrasted, PIPELINE_PATH_MAX, "%s/contrasted.%s", paths->base_dir, extention);
    snprintf(paths->rotation, PIPELINE_PATH_MAX, "%s/rotation.%s", paths->base_dir, extention);
    snprintf(paths->dilatation, PIPELINE_PATH_MAX, "%s/dilation.%s", paths->base_dir, extention);
    snprintf(paths->median_filter, PIPELINE_PATH_MAX, "%s/median_filter.%s", paths->base_dir, extention);
    snprintf(paths->grid_coloured, PIPELINE_PATH_MAX, "%s/grid_coloured.%s", paths->base_dir, extention);
    snprintf(paths->grid_gray, PIPELINE_PATH_MAX, "%s/grid_gray.%s", paths->base_dir, extention);
    snprintf(paths->letters_dir, PIPELINE_PATH_MAX, "%s/letters", paths->base_dir);
    snprintf(paths->words_dir, PIPELINE_PATH_MAX, "%s/words", paths->base_dir);

    if (make_dir(OUT_DIR) || make_dir(paths->base_dir) || make_dir(paths->letters_dir) ||
        make_dir(paths->words_dir))
        return -1;
    return 0;
}

/* reduces the image keeping the darkest pixel of each block, so thin grid lines survive */
static SDL_Surface *ink_thumbnail(const SDL_Surface *surface, int size) {
    int longest = surface->w > surface->h ? surface->w : surface->h;
    int factor = (longest + size - 1) / size;
    if (factor < 1) factor = 1;

    SDL_Surface *thumbnail = SDL_CreateRGBSurfaceWithFormat(0, (surface->w + factor - 1) / factor,
                                                            (surface->h + factor - 1) / factor, 32,
                                                            SDL_PIXELFORMAT_RGBA32);
    if (!thumbnail) return NULL;

    const uint8_t *src = surface->pixels;
    uint8_t *dst = thumbnail->pixels;
    for (int y = 0; y < thumbnail->h; y++) {
        for (int x = 0; x < thumbnail->w; x++) {
            uint8_t darkest = 255;
            for (int sy = y * factor; sy < (y + 1) * factor && sy < surface->h; sy++) {
                for (int sx = x * factor; sx < (x + 1) * factor && sx < surface->w; sx++) {
                    uint8_t value = src[sy * surface->pitch + sx * 4];
                    if (value < darkest) darkest = value;
                }
            }
            uint8_t *pixel = dst + y * thumbnail->pitch + x * 4;
            pixel[0] = pixel[1] = pixel[2] = darkest;
            pixel[3] = 255;
        }
    }
    return thumbnail;
}

static Solver_Status detect_angle(const SDL_Surface *image, int *angle) {
    SDL_Surface *thumbnail = ink_thumbnail(image, DESKEW_SIZE);
    if (!thumbnail) return STATUS_OOM;

    Solver_Status status = binarize(thumbnail, DESKEW_THRESHOLD);
    if (status == STATUS_OK) status = detect_skew_angle(thumbnail, DESKEW_MAX_ANGLE, angle);
    SDL_FreeSurface(thumbnail);
    return status;
}

void pipeline_free(Pipeline *pipeline) {
    SDL_FreeSurface(pipeline->image);
    SDL_FreeSurface(pipeline->coloured);
    pipeline->image = NULL;
    pipeline->coloured = NULL;
}

bool pipeline_preprocess(Pipeline *pipeline, const char *path) {
    pipeline_free(pipeline);
    *pipeline = (Pipeline){0};
    if (prepare_outputs(path, pipeline)) return false;

    const char *extention = pipeline->extention;
    SDL_Surface *loaded = IMG_Load(path);
    if (!loaded) {
        warnx("load %s: %s", path, SDL_GetError());
        return false;
    }
    pipeline->image = SDL_ConvertSurfaceFormat(loaded, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(loaded);
    if (!pipeline->image) goto sdl_fail;

    pipeline->coloured = SDL_DuplicateSurface(pipeline->image);
    if (!pipeline->coloured) goto sdl_fail;

    grayscale(pipeline->image);
    save_image(pipeline->image, pipeline->paths.grayscale, extention);

    if (contrast(pipeline->image) != STATUS_OK) goto fail;
    save_image(pipeline->image, pipeline->paths.contrasted, extention);

    if (detect_angle(pipeline->image, &pipeline->detected_angle) != STATUS_OK) goto fail;
    printf("detected skew angle: %d\n", pipeline->detected_angle);
    return true;

sdl_fail:
    warnx("pipeline: %s", SDL_GetError());
fail:
    warnx("pipeline: pre-processing failed");
    pipeline_free(pipeline);
    return false;
}

bool pipeline_export(Pipeline *pipeline, int32_t angle) {
    if (!pipeline->image || !pipeline->coloured) {
        warnx("pipeline: nothing pre-processed to export");
        return false;
    }
    const char *extention = pipeline->extention;
    PipelinePaths *paths = &pipeline->paths;

    SDL_Surface *image = NULL;
    SDL_Surface *coloured = NULL;
    SDL_Surface *coloured_grid = NULL;
    SDL_Surface *grid_gray = NULL;
    SDL_Surface *without_noise = NULL;
    SDL_Surface *gray = NULL;
    SDL_Surface *dilated = NULL;
    Boxes *words = NULL;
    Box grid = {0};
    Solver_Status status;
    int rx;
    bool ok = false;

    clear_cells(paths->letters_dir);
    clear_words(paths->words_dir);

    image = SDL_DuplicateSurface(pipeline->image);
    coloured = SDL_DuplicateSurface(pipeline->coloured);
    if (!image || !coloured) goto sdl_fail;

    if (rotate_surface(&image, angle) != STATUS_OK || rotate_surface(&coloured, angle) != STATUS_OK) {
        warnx("rotation by %d degrees failed", (int)angle);
        goto cleanup;
    }
    printf("rotated by %d degrees\n", (int)angle);
    save_image(image, paths->rotation, extention);

    status = export_letters(image, paths->letters_dir, &grid);
    if (status == STATUS_GRID_NOT_FOUND) {
        printf("switching to gridless detection\n");
        status = export_gridless_letters(image, paths->letters_dir, &grid);
    }
    if (status != STATUS_OK) {
        warnx("letter export failed: status %d", (int)status);
        goto cleanup;
    }

    coloured_grid = extract_cell(coloured, grid.x, grid.y, grid.w, grid.h);
    if (!coloured_grid) goto sdl_fail;
    save_image(coloured_grid, paths->grid_coloured, extention);

    grid_gray = extract_cell(image, grid.x, grid.y, grid.w, grid.h);
    if (!grid_gray) goto sdl_fail;
    save_image(grid_gray, paths->grid_gray, extention);

    without_noise = SDL_ConvertSurface(image, image->format, 0);
    if (!without_noise) goto sdl_fail;

    median_filter(image, 1, 1);
    save_image(image, paths->median_filter, extention);

    gray = SDL_ConvertSurface(image, image->format, 0);
    dilated = SDL_ConvertSurface(image, image->format, 0);
    if (!gray || !dilated) goto sdl_fail;

    remove_grid(grid, dilated);

    rx = image->w / 75;
    if (rx < 1) rx = 1;
    dilatation(dilated, rx, 1);
    save_image(dilated, paths->dilatation, extention);

    words = locate_wordsToSearch(dilated, gray);
    if (!words) {
        warnx("words location failed");
        goto cleanup;
    }
    parse_words(without_noise, without_noise, words, paths->words_dir);

    ok = true;
    goto cleanup;

sdl_fail:
    warnx("pipeline: %s", SDL_GetError());
cleanup:
    if (words) {
        free(words->boxes);
        free(words);
    }
    SDL_FreeSurface(dilated);
    SDL_FreeSurface(gray);
    SDL_FreeSurface(without_noise);
    SDL_FreeSurface(grid_gray);
    SDL_FreeSurface(coloured_grid);
    SDL_FreeSurface(coloured);
    SDL_FreeSurface(image);
    return ok;
}
