#pragma once
#include <SDL2/SDL.h>

typedef struct Palette {
    SDL_Color c50;
    SDL_Color c100;
    SDL_Color c200;
    SDL_Color c300;
    SDL_Color c400;
    SDL_Color c500;
    SDL_Color c600;
    SDL_Color c700;
    SDL_Color c800;
    SDL_Color c900;
    SDL_Color c950;
} Palette;
extern const struct Palette * palette;

#define DECLARE_PALETTE(name) extern const Palette palette_##name;
extern const struct SDL_Color WHITE_COLOR;
extern const struct SDL_Color BLACK_COLOR;

DECLARE_PALETTE(red)
DECLARE_PALETTE(orange)
DECLARE_PALETTE(amber)
DECLARE_PALETTE(yellow)
DECLARE_PALETTE(lime)
DECLARE_PALETTE(green)
DECLARE_PALETTE(emerald)
DECLARE_PALETTE(teal)
DECLARE_PALETTE(cyan)
DECLARE_PALETTE(sky)
DECLARE_PALETTE(blue)
DECLARE_PALETTE(indigo)
DECLARE_PALETTE(violet)
DECLARE_PALETTE(purple)
DECLARE_PALETTE(fuchsia)
DECLARE_PALETTE(pink)
DECLARE_PALETTE(rose)
DECLARE_PALETTE(slate)
DECLARE_PALETTE(gray)
DECLARE_PALETTE(zinc)
DECLARE_PALETTE(neutral)
DECLARE_PALETTE(stone)
DECLARE_PALETTE(mauve)
DECLARE_PALETTE(olive)
DECLARE_PALETTE(mist)
DECLARE_PALETTE(taupe)
