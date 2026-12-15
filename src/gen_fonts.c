#include "normalize.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define CELL 64
#define GRID_GRAY 100

/*
 * return a random double between min and max
 */
static double get_random_between(double min, double max) {
    return min + (max - min) * ((double)rand() / RAND_MAX);
}

/*
 * Render the letter with the font (black on white) and return its gray levels
 * in an allocated array of size w * h. Return NULL if it failed.
 */
static double *get_letter_pixels(TTF_Font *font, char letter, int *w, int *h) {
    char txt[2] = {letter, '\0'};
    SDL_Color black = {0, 0, 0, 255};
    SDL_Color white = {255, 255, 255, 255};

    SDL_Surface *glyph = TTF_RenderText_Shaded(font, txt, black, white);
    if (!glyph) return NULL;

    SDL_Surface *rgba = SDL_ConvertSurfaceFormat(glyph, SDL_PIXELFORMAT_RGBA32, 0);
    SDL_FreeSurface(glyph);
    if (!rgba) return NULL;

    *w = rgba->w;
    *h = rgba->h;
    double *res = malloc(sizeof(double) * (*w) * (*h));
    if (!res) {
        printf("Error: malloc failed.\n");
        SDL_FreeSurface(rgba);
        return NULL;
    }

    // r = g = b because it is gray, so we only read r
    Uint8 *pixels = rgba->pixels;
    for (int y = 0; y < *h; y++)
        for (int x = 0; x < *w; x++)
            res[y * (*w) + x] = pixels[y * rgba->pitch + 4 * x];

    SDL_FreeSurface(rgba);
    return res;
}

static double get_pixel_interpolated(double *letter, int w, int h, double u, double v) {
    int x = (int)floor(u);
    int y = (int)floor(v);
    if (x < 0 || y < 0 || x + 1 >= w || y + 1 >= h) return 255.;

    double dx = u - x;
    double dy = v - y;

    double top_left = letter[y * w + x];
    double top_right = letter[y * w + x + 1];
    double bottom_left = letter[(y + 1) * w + x];
    double bottom_right = letter[(y + 1) * w + x + 1];

    return (1 - dx) * (1 - dy) * top_left
         + dx * (1 - dy) * top_right
         + (1 - dx) * dy * bottom_left
         + dx * dy * bottom_right;
}

/*
 * Sometimes draw a piece of grid line on the left or top border, like in the real cells cut out of a grid
 */
static void add_grid_line(SDL_Surface *cell) {
    if (rand() % 3 != 0) return;

    Uint8 *pixels = cell->pixels;
    int pos = rand() % 3;
    for (int k = 0; k < CELL; k++) {
        Uint8 *left = pixels + k * cell->pitch + 4 * pos;
        Uint8 *top = pixels + pos * cell->pitch + 4 * k;

        if (rand() % 2) left[0] = left[1] = left[2] = GRID_GRAY;
        else top[0] = top[1] = top[2] = GRID_GRAY;
    }
}

/*
 * Return NULL if it failed
 * return an allocated CELL * CELL surface with the letter slightly rotated, stretched and moved
 */
static SDL_Surface *render_cell(TTF_Font *font, char letter) {
    int w, h;
    double *pixels_letter = get_letter_pixels(font, letter, &w, &h);
    if (!pixels_letter) return NULL;

    double angle = get_random_between(-4, 4) * M_PI / 180.; // in radians for cos/sin
    double stretch_x = get_random_between(0.85, 1.15);
    double stretch_y = get_random_between(0.9, 1.1);
    double offset_x = get_random_between(-4, 4);
    double offset_y = get_random_between(-4, 4);
    double c = cos(angle);
    double s = sin(angle);

    SDL_Surface *cell = SDL_CreateRGBSurfaceWithFormat(0, CELL, CELL, 32, SDL_PIXELFORMAT_RGBA32);
    if (!cell) {
        printf("Error: %s\n", SDL_GetError());
        free(pixels_letter);
        return NULL;
    }

    // For each pixel of the cell, we look where it comes from in the letter
    Uint8 *pixels = cell->pixels;
    for (int y = 0; y < CELL; y++) {
        for (int x = 0; x < CELL; x++) {
            // position from the center of the cell
            double from_center_x = x - CELL / 2. - offset_x;
            double from_center_y = y - CELL / 2. - offset_y;

            // undo the rotation and the stretch, then go back in the letter's coordinates
            double u = (c * from_center_x + s * from_center_y) / stretch_x + w / 2.;
            double v = (-s * from_center_x + c * from_center_y) / stretch_y + h / 2.;

            Uint8 gray = (Uint8)get_pixel_interpolated(pixels_letter, w, h, u, v);
            Uint8 *p = pixels + y * cell->pitch + 4 * x;
            p[0] = gray; // r
            p[1] = gray; // g
            p[2] = gray; // b
            p[3] = 255;  // and a
        }
    }
    free(pixels_letter);

    add_grid_line(cell);
    return cell;
}

/*
 * Write a single line in the csv
 */
static void write_letter(FILE *file, int label, double *input) {
    fprintf(file, "%d", label);
    for (size_t k = 0; k < 784; k++) fprintf(file, ",%d", (int)lround(input[k] * 255.));
    fprintf(file, "\n");
}

int main(int argc, char *argv[]) {
    if (argc < 4) {
        printf("Too few args.\n");
        return 1;
    }

    int variants = atoi(argv[2]);
    if (variants <= 0) {
        printf("Error: the number of variants must be > 0.\n");
        return 1;
    }

    FILE *file = fopen(argv[1], "w");
    if (!file) {
        printf("Error: cannot write into '%s'.\n", argv[1]);
        return 1;
    }

    if (SDL_Init(0) != 0 || TTF_Init() != 0) {
        printf("Error: SDL/TTF init failed.\n");
        fclose(file);
        return 1;
    }

    srand(42); // always the same dataset

    size_t tot = 0;
    for (int f = 3; f < argc; f++) {
        size_t nb_font = 0;

        TTF_Font *probe = TTF_OpenFont(argv[f], 28);
        if (!probe) {
            printf("Skip font %s: %s\n", argv[f], TTF_GetError());
            continue;
        }
        long nb_faces = TTF_FontFaces(probe);
        TTF_CloseFont(probe);

        long faces[64];
        int nb_upright = 0;
        for (long i = 0; i < nb_faces && nb_upright < 64; i++) {
            TTF_Font *face = TTF_OpenFontIndex(argv[f], 28, i);
            if (!face) continue;
            const char *style = TTF_FontFaceStyleName(face);
            if (!style || (!strstr(style, "Italic") && !strstr(style, "Oblique")))
                faces[nb_upright++] = i;
            TTF_CloseFont(face);
        }
        if (nb_upright == 0) faces[nb_upright++] = 0;

        for (int v = 0; v < variants; v++) {
            int size = 18 + rand() % 38;
            TTF_Font *font = TTF_OpenFontIndex(argv[f], size, faces[v % nb_upright]);
            if (!font) {
                printf("Skip font %s: %s\n", argv[f], TTF_GetError());
                break;
            }

            // bold one time out of 6
            if (rand() % 6 == 0) TTF_SetFontStyle(font, TTF_STYLE_BOLD);
            else TTF_SetFontStyle(font, TTF_STYLE_NORMAL);

            for (char letter = 'A'; letter <= 'Z'; letter++) {
                SDL_Surface *cell = render_cell(font, letter);
                if (!cell) continue;

                double input[784];
                int err = normalize_letter(cell, input); // same as the cells of a grid
                SDL_FreeSurface(cell);
                if (err) continue;

                write_letter(file, letter - 'A', input);
                nb_font++;
            }
            TTF_CloseFont(font);
        }

        printf("%-60s %zu images\n", argv[f], nb_font);
        tot += nb_font;
    }

    printf("Total: %zu images written to %s\n", tot, argv[1]);
    fclose(file);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
