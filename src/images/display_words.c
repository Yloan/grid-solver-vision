#include "images.h"
#include <SDL2/SDL.h>

void display_words_list(SDL_Surface *s, SDL_Renderer *renderer, Boxes *words,int scroll_y) {
    int offset = 40;
    SDL_Texture *t = SDL_CreateTextureFromSurface(renderer, s);
    if(t == NULL)
    {
        return;
    }
    for (size_t i = 0; i < words->size; i++) {
        SDL_Rect word = {
            .x = words->boxes[i].x,
            .y = words->boxes[i].y,
            .w = words->boxes[i].w,
            .h = words->boxes[i].h,
        };

        SDL_Rect location = {
            .x = s->w / 2 - (word.w / 2),
            .y = (s->h / words->size) * i + offset - scroll_y,

            .w = words->boxes[i].w,
            .h = words->boxes[i].h,
        };
        
        SDL_RenderCopy(renderer, t, &word, &location);
    }
    SDL_DestroyTexture(t);
}
