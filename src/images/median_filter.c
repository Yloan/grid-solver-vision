#include "images.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void median_filter(SDL_Surface *s, int rx, int ry) {
    if (!s || rx <= 0 || ry <= 0) return;

    int wx = 2 * rx + 1;
    int wy = 2 * ry + 1;
    if (s->w < wx || s->h < wy) return;

    int pitch = s->pitch / 4;
    Uint32 *pixels = (Uint32 *)s->pixels;

    Uint32 *copy = malloc((size_t)s->pitch * s->h);
    if (!copy) return;
    memcpy(copy, pixels, (size_t)s->pitch * s->h);

    int half = wx * wy / 2;
    for (int y = ry; y < s->h - ry; y++) {
        for (int x = rx; x < s->w - rx; x++) {
            int hist[256] = {0};

            for (int yy = -ry; yy <= ry; yy++) {
                for (int xx = -rx; xx <= rx; xx++) {
                    Uint8 r, g, b;
                    SDL_GetRGB(copy[(y + yy) * pitch + (x + xx)], s->format, &r, &g, &b);
                    hist[luminance(r, g, b)]++;
                }
            }

            int med = 0, acc = hist[0];
            while (acc <= half) acc += hist[++med];

            pixels[y * pitch + x] = SDL_MapRGB(s->format, med, med, med);
        }
    }
    free(copy);
}
