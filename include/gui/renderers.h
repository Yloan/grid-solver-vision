#pragma once
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL.h>
#include <stdbool.h>

typedef struct Text {
    int w;
    int h;
    SDL_Texture * texture; 
} Text;

int create_text(
    SDL_Renderer * renderer,
    Text * text,
    char * content, 
    SDL_Rect * rect,
    TTF_Font * font,
    const SDL_Color * color);

int render_rect(SDL_Renderer * renderer, SDL_Color color, SDL_Rect * rect, bool fill);
int render_text(SDL_Renderer * renderer, Text * text, SDL_Rect * rect, SDL_Color color);
int render_texture(SDL_Renderer * renderer, SDL_Texture * texture, SDL_Rect * rect);

typedef enum hover_states {HOVER_ENTER, HOVER_LEAVE} hover_states;