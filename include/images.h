#ifndef IMAGE_H
#define IMAGE_H
#include "errors.h"
#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct Box {
    int x, y;
    int w, h;
} Box;

typedef struct Boxes {
    Box *boxes;
    size_t size;
} Boxes;

struct span {
    int min_x, max_x;
    int min_y, max_y;
    int count; // number of ink pixels
};

// bitmap
SDL_Surface *load_image(const char *path);
void save_image(SDL_Surface *image, const char *path, const char *extention);

// Grayscale
void grayscale(SDL_Surface *surface);

// Helper
#define INK_THRESHOLD 245
#define INK_LOCAL_RADIUS 8
#define INK_LOCAL_CONTRAST 4
char *get_ends(const char *path, char c);
const char *get_start(const char *path, char c);
Uint8 luminance(Uint8 r, Uint8 g, Uint8 b);
Uint32 **to_two_dimensionnal(Uint32 *pixels, int w, int h);
uint8_t ink_threshold(const SDL_Surface *surface);
SDL_Surface *create_ink_mask(const SDL_Surface *surface);

// dilatation
void dilatation(SDL_Surface *i, int size_chunk_x, int size_chunk_y);

// locate
Boxes *locate_wordsToSearch(SDL_Surface *image, SDL_Surface *gray);

// Display_words
void display_words_list(SDL_Surface *s, SDL_Renderer *renderer, Boxes *words,int scroll_y);

// words list
int get_words_list(struct Boxes *words, int **keep);

// parsing_words
int parse_words(SDL_Surface *image,SDL_Surface *out_image, Boxes *words, const char *root);
size_t find_words_components(int *m, int w, struct Box cb, int *stack, struct span *comps);
void merge_span(struct span *into, struct span c);
int is_short(struct span c, int hi);
int compare_spans(const void *a, const void *b);

// median filter
void median_filter(SDL_Surface *s, int rx, int ry);

// remove grid
void remove_grid(struct Box grid, SDL_Surface *image);

Solver_Status contrast(SDL_Surface * surface);
Solver_Status rotate_surface(SDL_Surface ** surface, int32_t angle);
Solver_Status export_letters(SDL_Surface *surface, char *letters_out, Box *g);
Solver_Status export_gridless_letters(SDL_Surface *surface, char *letters_out, Box *g);
SDL_Surface *extract_cell(SDL_Surface *source, int x, int y, int w, int h);
Solver_Status detect_skew_angle(SDL_Surface *surface, int max_angle, int *best_angle);

// pipeline
#define PIPELINE_PATH_MAX 512

typedef struct PipelinePaths {
    char base_dir[PIPELINE_PATH_MAX - 32];
    char grayscale[PIPELINE_PATH_MAX];
    char contrasted[PIPELINE_PATH_MAX];
    char rotation[PIPELINE_PATH_MAX];
    char dilatation[PIPELINE_PATH_MAX];
    char median_filter[PIPELINE_PATH_MAX];
    char grid_coloured[PIPELINE_PATH_MAX];
    char grid_gray[PIPELINE_PATH_MAX];
    char letters_dir[PIPELINE_PATH_MAX];
    char words_dir[PIPELINE_PATH_MAX];
} PipelinePaths;

typedef struct Pipeline {
    PipelinePaths paths;
    char extention[16];
    int detected_angle;
    SDL_Surface *image;
    SDL_Surface *coloured;
} Pipeline;

bool pipeline_preprocess(Pipeline *pipeline, const char *path);
bool pipeline_export(Pipeline *pipeline, int32_t angle);
void pipeline_free(Pipeline *pipeline);
#endif /* IMAGE_H */
