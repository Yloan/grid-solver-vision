#include "gui/renderers.h"
#include "SDL_render.h"
#include "SDL_stdinc.h"
#include "gui/constants.h"
#include "gui/utils.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <stdbool.h>
#include <stdlib.h>


int create_text(
    SDL_Renderer * renderer,
    Text * text,
    char * content, 
    SDL_Rect * rect,
    TTF_Font * font,
    const SDL_Color * color) {

  SDL_Surface * surface = TTF_RenderText_Blended(font, content, *color);
  // TTF_ExitOn(surface, NULL, "render_text (upload)");
  SDL_Texture * texture = SDL_CreateTextureFromSurface(renderer, surface);
  // SDL_ExitOn(texture, NULL, "create_texture (upload_text)");

  text->texture = texture;
  text->h = surface->h;
  text->w = surface->w;

  rect->w = text->w / RENDER_SCALE;
  rect->h = text->h / RENDER_SCALE;

  SDL_FreeSurface(surface);
  return EXIT_SUCCESS;
}

int render_text(SDL_Renderer * renderer, Text * text, SDL_Rect * rect, SDL_Color color) {
    SDL_SetRenderDrawColorColor(renderer, color);

    SDL_RenderCopy(renderer, text->texture, NULL, rect);

    return EXIT_SUCCESS;
}
int render_rect(SDL_Renderer * renderer, SDL_Color color, SDL_Rect * rect, bool fill) {
    SDL_SetRenderDrawColorColor(renderer, color);

    if (fill) {
        SDL_ExitNotOn(SDL_RenderFillRect(renderer, rect), 0, "render_rect+fill");
    } else {
        SDL_ExitNotOn(SDL_RenderDrawRect(renderer, rect), 0, "render_rect+draw");
    }
    
    return EXIT_SUCCESS;
}

int render_texture(SDL_Renderer * renderer, SDL_Texture * texture, SDL_Rect * rect) {
   SDL_ExitNotOn(SDL_RenderCopy(renderer, texture, NULL, rect), 0, "render_texture");
   return EXIT_SUCCESS;
}