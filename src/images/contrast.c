#include "SDL_pixels.h"
#include "SDL_surface.h"
#include "errors.h"
#include <stdint.h>
Solver_Status contrast(SDL_Surface *surface) {
  if (surface == NULL)
    return STATUS_ARG_SURFACE_MISSING;
  if (surface->format->format != SDL_PIXELFORMAT_RGBA32) return STATUS_INVALID_SURFACE_FORMAT;
  int w = surface->w;
  int h = surface->h;
  int pitch = surface->pitch;
  uint8_t *pixels = surface->pixels;

  uint32_t histo[256] = {0};

  for (int y = 0; y < h; y++) {
    uint8_t *row = pixels + y * pitch;
    for (int x = 0; x < w; x++) {
      histo[row[1]]++;
      row += 4;
    }
  }

  size_t pixel_count = (size_t)w * (size_t)h;
  size_t bound = pixel_count / 100;
  size_t done = 0;

  int darkest_1 = 0;
  int brightest_1 = 0;

  for (int i = 0; i < 256; i++) {
    done += histo[i];
    if (done >= bound) {
      darkest_1 = i;
      break;
    }
  }
  done = 0;
  for (int i = 255; i >= 0; i--) {
    done += histo[i];
    if (done >= bound) {
      brightest_1 = i;
      break;
    }
  }

  if (brightest_1 <= darkest_1) {
    return STATUS_OK;
  }

  for (int y = 0; y < h; y++) {
    uint8_t *row = pixels + y * pitch;
    for (int x = 0; x < w; x++) {

      uint8_t gray = row[0];

      if (gray <= darkest_1)
        gray = 0;
      else if (gray >= brightest_1)
        gray = 255;
      else
        gray = (uint8_t)(((int)gray - darkest_1) * 255 /
                         (brightest_1 - darkest_1));

      row[0] = gray;
      row[1] = gray;
      row[2] = gray;
      row += 4;
    }
  }

  return STATUS_OK;
}