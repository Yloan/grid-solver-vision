#include <SDL2/SDL.h>
#include "network.h"

void init_window(SDL_Window **window, SDL_Renderer **renderer, const char *title)
{
    if (SDL_Init(SDL_INIT_VIDEO) < 0) return;

    *window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_RESIZABLE);
    *renderer = SDL_CreateRenderer(*window, 0, SDL_RENDERER_SOFTWARE | SDL_RENDERER_PRESENTVSYNC);
}

void terminate(SDL_Window *window, SDL_Renderer *renderer)
{
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
}
