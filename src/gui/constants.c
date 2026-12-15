#include "gui/constants.h"
SDL_Cursor * cursor_pointer;
SDL_Cursor * cursors_default;
SDL_Cursor * cursor_blocked;

float RENDER_SCALE = 1;

const int WINDOW_HEIGHT = 500;
const int WINDOW_WIDTH  = 888;

const int WINDOW_CENTER_X = (WINDOW_WIDTH / 2);
const int WINDOW_CENTER_Y = (WINDOW_HEIGHT / 2);

void init_constants(SDL_Renderer * renderer) {
    cursor_pointer = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    cursors_default = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    cursor_blocked = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NO);

    int out_w, out_h;
    SDL_GetRendererOutputSize(renderer, &out_w, &out_h);
    RENDER_SCALE = (float)out_w / WINDOW_WIDTH;  
}