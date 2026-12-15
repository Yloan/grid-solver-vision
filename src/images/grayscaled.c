#include "images.h"
#include <SDL2/SDL.h>

void grayscale(SDL_Surface *surface) {
  if (!surface)
    return;
  Uint32 *p = (Uint32 *)(surface->pixels);

  Uint32 size_in_bytes = surface->pitch * surface->h;

  Uint32 cur_location = 0;
  while (cur_location < size_in_bytes) {
    Uint8 r = 0;
    Uint8 g = 0;
    Uint8 b = 0;

    SDL_GetRGB(*p, surface->format, &r, &g, &b);

    Uint8 grayScale = 0.299 * r + 0.587 * g + 0.114 * b;

    *p = SDL_MapRGB(surface->format, grayScale, grayScale, grayScale);

    cur_location += sizeof(Uint32);
    p++;
  }
}
