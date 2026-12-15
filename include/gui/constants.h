#pragma  once
#include <SDL2/SDL.h>

extern SDL_Cursor * cursor_pointer;
extern SDL_Cursor * cursors_default;
extern SDL_Cursor * cursor_blocked;

extern float RENDER_SCALE;

extern const int WINDOW_HEIGHT;
extern const int WINDOW_WIDTH;

extern const int WINDOW_CENTER_X;
extern const int WINDOW_CENTER_Y;

void init_constants(SDL_Renderer * renderer);