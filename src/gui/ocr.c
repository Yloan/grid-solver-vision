#include "gui/ocr.h"
#include "network.h"
#include "normalize.h"
#include "solver.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define NETWORK_INPUT 784
#define NETWORK_HIDDEN 256
#define NETWORK_OUTPUT 26
#define CELL_PATH_MAX 1024
#define WORD_PADDING_RATIO 4

static network * load_model(const char * model_path) {
    size_t sizes_layers[] = {NETWORK_INPUT, NETWORK_HIDDEN, NETWORK_OUTPUT};
    network * net = make_network(sizes_layers, 2);
    if (!net) return NULL;
    if (load_network(net, model_path) != 0) {
        destroy_network(net);
        return NULL;
    }
    return net;
}

static char predict_letter(network * net, SDL_Surface * image) {
    double input[NETWORK_INPUT];
    if (normalize_letter(image, input) != 0) return UNKNOWN_LETTER;

    double * output = forward(net, input, NETWORK_INPUT);
    if (!output) return UNKNOWN_LETTER;

    size_t best = 0;
    for (size_t i = 1; i < NETWORK_OUTPUT; i++) {
        if (output[i] > output[best]) best = i;
    }
    free(output);
    return (char)('A' + best);
}

static SDL_Surface * pad_surface(SDL_Surface * image, int padding) {
    SDL_Surface * padded = SDL_CreateRGBSurfaceWithFormat(
        0, image->w + 2 * padding, image->h + 2 * padding, 32, SDL_PIXELFORMAT_RGBA32);
    if (!padded) return NULL;

    SDL_FillRect(padded, NULL, SDL_MapRGBA(padded->format, 255, 255, 255, 255));
    SDL_Rect dst = {padding, padding, image->w, image->h};
    SDL_SetSurfaceBlendMode(image, SDL_BLENDMODE_NONE);
    if (SDL_BlitSurface(image, NULL, padded, &dst) != 0) {
        SDL_FreeSurface(padded);
        return NULL;
    }
    return padded;
}

static char predict_file(network * net, const char * path, int padding_ratio) {
    SDL_Surface * image = IMG_Load(path);
    if (!image) {
        fprintf(stderr, "error - img_load %s failed: %s\n", path, IMG_GetError());
        return UNKNOWN_LETTER;
    }
    if (padding_ratio > 0) {
        SDL_Surface * padded = pad_surface(image, image->h / padding_ratio + 1);
        SDL_FreeSurface(image);
        if (!padded) return UNKNOWN_LETTER;
        image = padded;
    }
    char letter = predict_letter(net, image);
    SDL_FreeSurface(image);
    return letter;
}

/* ----------- GRID ----------- */

static bool parse_cell_name(const char * name, size_t * row, size_t * col) {
    int end = 0;
    return sscanf(name, "cell[%zu][%zu].png%n", row, col, &end) == 2 && end > 0 && name[end] == '\0';
}

static int grid_size(const char * letters_dir, size_t * rows, size_t * cols) {
    DIR * dir = opendir(letters_dir);
    if (!dir) {
        fprintf(stderr, "error - opendir %s failed\n", letters_dir);
        return -1;
    }

    *rows = 0;
    *cols = 0;
    struct dirent * entry;
    while ((entry = readdir(dir)) != NULL) {
        size_t row, col;
        if (!parse_cell_name(entry->d_name, &row, &col)) continue;
        if (row + 1 > *rows) *rows = row + 1;
        if (col + 1 > *cols) *cols = col + 1;
    }
    closedir(dir);

    if (*rows == 0 || *cols == 0) {
        fprintf(stderr, "error - no cell found in %s\n", letters_dir);
        return -1;
    }
    return 0;
}

static int read_grid(network * net, const char * letters_dir, LetterGrid * grid) {
    size_t rows, cols;
    if (grid_size(letters_dir, &rows, &cols) != 0) return -1;

    char * letters = malloc(rows * cols + 1);
    if (!letters) return -1;

    char path[CELL_PATH_MAX];
    for (size_t row = 0; row < rows; row++) {
        for (size_t col = 0; col < cols; col++) {
            snprintf(path, sizeof(path), "%s/cell[%zu][%zu].png", letters_dir, row, col);
            letters[row * cols + col] = predict_file(net, path, 0);
        }
    }
    letters[rows * cols] = '\0';

    grid->letters = letters;
    grid->rows = rows;
    grid->cols = cols;
    return 0;
}

/* ----------- WORDS ----------- */

static bool parse_word_name(const char * name, size_t * index) {
    int end = 0;
    return sscanf(name, "word_%zu%n", index, &end) == 1 && end > 0 && name[end] == '\0';
}

static int compare_indices(const void * a, const void * b) {
    size_t x = *(const size_t *)a;
    size_t y = *(const size_t *)b;
    return (x > y) - (x < y);
}

static size_t * word_indices(const char * words_dir, size_t * count) {
    *count = 0;
    DIR * dir = opendir(words_dir);
    if (!dir) {
        fprintf(stderr, "error - opendir %s failed\n", words_dir);
        return NULL;
    }

    size_t * indices = NULL;
    size_t capacity = 0;
    struct dirent * entry;
    while ((entry = readdir(dir)) != NULL) {
        size_t index;
        if (!parse_word_name(entry->d_name, &index)) continue;

        if (*count == capacity) {
            capacity = capacity ? capacity * 2 : 16;
            size_t * grown = realloc(indices, capacity * sizeof(size_t));
            if (!grown) {
                free(indices);
                closedir(dir);
                *count = 0;
                return NULL;
            }
            indices = grown;
        }
        indices[(*count)++] = index;
    }
    closedir(dir);

    if (indices) qsort(indices, *count, sizeof(size_t), compare_indices);
    return indices;
}

static char * read_word(network * net, const char * word_dir) {
    char path[CELL_PATH_MAX + 64];
    size_t length = 0;
    for (;;) {
        snprintf(path, sizeof(path), "%s/letter_%zu.png", word_dir, length + 1);
        if (access(path, F_OK) != 0) break;
        length++;
    }
    if (length == 0) return NULL;

    char * word = malloc(length + 1);
    if (!word) return NULL;
    for (size_t i = 0; i < length; i++) {
        snprintf(path, sizeof(path), "%s/letter_%zu.png", word_dir, i + 1);
        word[i] = predict_file(net, path, WORD_PADDING_RATIO);
    }
    word[length] = '\0';
    return word;
}

static int read_words(network * net, const char * words_dir, WordList * list) {
    size_t count;
    size_t * indices = word_indices(words_dir, &count);
    if (count == 0) {
        free(indices);
        return -1;
    }

    list->words = calloc(count, sizeof(Word));
    if (!list->words) {
        free(indices);
        return -1;
    }

    char word_dir[CELL_PATH_MAX];
    for (size_t i = 0; i < count; i++) {
        snprintf(word_dir, sizeof(word_dir), "%s/word_%zu", words_dir, indices[i]);
        char * word = read_word(net, word_dir);
        if (!word) continue;
        list->words[list->count++] = (Word){
            .word = word,
            .x0 = WORD_NOT_FOUND, .y0 = WORD_NOT_FOUND,
            .x1 = WORD_NOT_FOUND, .y1 = WORD_NOT_FOUND,
        };
    }
    free(indices);
    return list->count > 0 ? 0 : -1;
}

/* ----------- API ----------- */

int recognize(const char * letters_dir, const char * words_dir, const char * model_path, OcrResult * result) {
    *result = (OcrResult){0};

    network * net = load_model(model_path);
    if (!net) return -1;

    if (read_grid(net, letters_dir, &result->grid) != 0) {
        destroy_network(net);
        return -1;
    }
    if (read_words(net, words_dir, &result->words) != 0) {
        fprintf(stderr, "error - no word recognized in %s\n", words_dir);
        free_word_list(&result->words);
    }

    destroy_network(net);
    return 0;
}

void solve_words(OcrResult * result) {
    LetterGrid * grid = &result->grid;
    for (size_t i = 0; i < result->words.count; i++) {
        Word * word = &result->words.words[i];
        uint64_t found = UINT64_MAX;
        if (grid->letters) found = solver(word->word, grid->letters, (uint32_t)grid->cols, (uint32_t)grid->rows);

        if (found == UINT64_MAX) {
            word->x0 = word->y0 = word->x1 = word->y1 = WORD_NOT_FOUND;
            continue;
        }
        decode_coords(found, word->y0, word->x0, word->y1, word->x1);
    }
}

void free_letter_grid(LetterGrid * grid) {
    free(grid->letters);
    *grid = (LetterGrid){0};
}

void free_word_list(WordList * list) {
    for (size_t i = 0; i < list->count; i++) free(list->words[i].word);
    free(list->words);
    *list = (WordList){0};
}

void free_ocr_result(OcrResult * result) {
    free_letter_grid(&result->grid);
    free_word_list(&result->words);
}
