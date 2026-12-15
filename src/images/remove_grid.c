#include "images.h"

void remove_grid(Box grid, SDL_Surface *image) {
    if (!image || grid.w <= 0 || grid.h <= 0) return;
    SDL_Rect r = { grid.x, grid.y, grid.w, grid.h };
    SDL_FillRect(image, &r, SDL_MapRGB(image->format, 255, 255, 255));
}
