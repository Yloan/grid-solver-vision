#include <SDL2/SDL.h>

void center_rect(SDL_Rect * rect, int w, int h) {
    rect->x = (w / 2) - (rect->w / 2);
    rect->y = (h / 2) - (rect->h / 2);    
}