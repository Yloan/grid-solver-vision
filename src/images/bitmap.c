#include "images.h"
#include <SDL2/SDL_image.h>
#include <err.h>
#include <string.h>

SDL_Surface *load_image(const char *path) {
  if (!path)
    return NULL;
  SDL_Surface *image = IMG_Load(path);
  if (!image) {
    errx(-1, "%s\n", SDL_GetError());
  }

  return image;
}

void save_image(SDL_Surface *image, const char *path, const char *extention) {
  if (strcmp(extention, "png") == 0) {
    if (IMG_SavePNG(image, path) < 0) {
      errx(-1, "%s\n", SDL_GetError());
    }
  } else if (strcmp(extention, "jpg") == 0) {
    if (IMG_SaveJPG(image, path, 50) < 0) {
      errx(-1, "%s\n", SDL_GetError());
    }
  }
}
