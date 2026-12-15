#pragma once 
#include "SDL2/SDL_ttf.h"
typedef struct FontRegistry {
    TTF_Font * inter_16; 
} FontRegistry;

extern FontRegistry font_registry;
int init_fonts(void);
TTF_Font * open_inter(int logical_size);