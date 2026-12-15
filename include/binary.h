#ifndef BINARY_H
#define BINARY_H
#include <SDL2/SDL.h>
#include<stdint.h>
#include "errors.h"

Solver_Status binarize(SDL_Surface *surface,uint8_t threshold);
#endif