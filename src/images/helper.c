#include "images.h"
#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Get the string after the character 'c' of 'path'.
 */
char *get_ends(const char *path, char c) {
  size_t i = 0;
  while (path[i] != c && path[i] != '\0')
    i++;

  // printf("'.' present at index: %zu.\n, extention chould be: %s.\n", i, path
  // + i + 1);

  size_t len = strlen(path + i + 1);

  char *extention = malloc(len + 1);
  if (!extention)
    return NULL;

  memcpy(extention, path + i + 1, len + 1);

  return extention;
}

const char *get_start(const char *path, char c) {
  const char *p = strrchr(path, c);
  if (p == NULL)
    return NULL;

  return p;
}

/*
 * Luminance computation, in order to compare the pixel in the next function
 */
Uint8 luminance(Uint8 r, Uint8 g, Uint8 b) {
  return (Uint8)((r * 299 + g * 587 + b * 114) / 1000);
}

uint8_t ink_threshold(const SDL_Surface *surface) {
  uint64_t histogram[256] = {0};
  uint64_t total = (uint64_t)surface->w * surface->h;
  uint64_t sum = 0;
  for (int y = 0; y < surface->h; y++) {
    const uint8_t *row =
        (const uint8_t *)surface->pixels + (size_t)y * surface->pitch;
    for (int x = 0; x < surface->w; x++) {
      uint8_t gray = row[4 * x + 1];
      histogram[gray]++;
      sum += gray;
    }
  }

  uint64_t count = 0;
  uint64_t partial = 0;
  double best = -1.0;
  uint8_t threshold = 0;
  for (int i = 0; i < 255; i++) {
    count += histogram[i];
    partial += histogram[i] * i;
    if (count == 0 || count == total)
      continue;
    double difference =
        (double)partial / count - (double)(sum - partial) / (total - count);
    double score = (double)count * (total - count) * difference * difference;
    if (score > best) {
      best = score;
      threshold = (uint8_t)i;
    }
  }
  return threshold;
}

/*
 * Return a new RGBA32 surface where ink pixels are black, 0, and the bg is
 * white, 255
 */
SDL_Surface *create_ink_mask(const SDL_Surface *surface) {
  size_t stride = (size_t)surface->w + 1;
  size_t height = (size_t)surface->h + 1;
  if (height > SIZE_MAX / stride / sizeof(uint64_t))
    return NULL;

  uint64_t *sum = calloc(stride * height, sizeof *sum);
  if (!sum)
    return NULL;

  SDL_Surface *mask = SDL_CreateRGBSurfaceWithFormat(
      0, surface->w, surface->h, 32, SDL_PIXELFORMAT_RGBA32);
  if (!mask) {
    free(sum);
    return NULL;
  }

  for (int y = 0; y < surface->h; y++) {
    const uint8_t *row =
        (const uint8_t *)surface->pixels + (size_t)y * surface->pitch;
    uint64_t row_sum = 0;
    for (int x = 0; x < surface->w; x++) {
      row_sum += row[4 * x + 1];
      sum[((size_t)y + 1) * stride + x + 1] =
          sum[(size_t)y * stride + x + 1] + row_sum;
    }
  }

  for (int y = 0; y < surface->h; y++) {
    const uint8_t *src =
        (const uint8_t *)surface->pixels + (size_t)y * surface->pitch;
    uint8_t *dst = (uint8_t *)mask->pixels + (size_t)y * mask->pitch;
    int y0 = y > INK_LOCAL_RADIUS ? y - INK_LOCAL_RADIUS : 0;
    int y1 = y + INK_LOCAL_RADIUS + 1;
    if (y1 > surface->h)
      y1 = surface->h;

    for (int x = 0; x < surface->w; x++) {
      int x0 = x > INK_LOCAL_RADIUS ? x - INK_LOCAL_RADIUS : 0;
      int x1 = x + INK_LOCAL_RADIUS + 1;
      if (x1 > surface->w)
        x1 = surface->w;

      uint64_t total =
          sum[(size_t)y1 * stride + x1] - sum[(size_t)y0 * stride + x1] -
          sum[(size_t)y1 * stride + x0] + sum[(size_t)y0 * stride + x0];
      uint64_t area = (uint64_t)(x1 - x0) * (y1 - y0);
      uint32_t gray = src[4 * x + 1];
      bool ink =
          gray < INK_THRESHOLD && (gray + INK_LOCAL_CONTRAST) * area < total;

      dst[4 * x] = ink ? 0 : 255;
      dst[4 * x + 1] = ink ? 0 : 255;
      dst[4 * x + 2] = ink ? 0 : 255;
      dst[4 * x + 3] = 255;
    }
  }

  free(sum);
  return mask;
}

void merge_span(struct span *into, struct span c) {
    if (c.min_x < into->min_x) into->min_x = c.min_x;
    if (c.max_x > into->max_x) into->max_x = c.max_x;
    if (c.min_y < into->min_y) into->min_y = c.min_y;
    if (c.max_y > into->max_y) into->max_y = c.max_y;
    into->count += c.count;
}

int is_short(struct span c, int hi) {
    return (c.max_y - c.min_y + 1) * 2 < hi;
}

int compare_spans(const void *a, const void *b) {
    return ((const struct span *)a)->min_x - ((const struct span *)b)->min_x;
}

/*
 * flood fill (8-connectivity) the ink of the word box: each connected group of
 * dark pixels is a letter, or a piece of one
*/
size_t find_words_components(int *m, int w, struct Box cb, int *stack, struct span *comps) {
    size_t n = 0;
    for (int y = cb.y; y < cb.y + cb.h; y++) {
        for (int x = cb.x; x < cb.x + cb.w; x++) {
            if (m[y * w + x] != 1) continue;

            struct span c = { .min_x = x, .max_x = x, .min_y = y, .max_y = y, .count = 0 };
            int top = 0;
            stack[top++] = y * w + x;
            m[y * w + x] = (int)(n + 2); // visited
            while (top > 0) {
                int p = stack[--top];
                int px = p % w, py = p / w;
                merge_span(&c, (struct span){ px, px, py, py, 1 });

                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        int nx = px + dx, ny = py + dy;
                        if (nx < cb.x || nx >= cb.x + cb.w || ny < cb.y || ny >= cb.y + cb.h) continue;
                        if (m[ny * w + nx] != 1) continue;
                        m[ny * w + nx] = (int)(n + 2);
                        stack[top++] = ny * w + nx;
                    }
                }
            }
            comps[n++] = c;
        }
    }
    return n;
}
