#pragma once
#include <SDL2/SDL.h>

#define ERR_OUTPUT stderr
#define STD_OUTPUT stdout

#define err(...) (fprintf(ERR_OUTPUT, "error - " __VA_ARGS__), fputc('\n', ERR_OUTPUT))
#define info(...)(fprintf(STD_OUTPUT, "info - " __VA_ARGS__), fputc('\n', STD_OUTPUT))
#ifdef DEBUG
#define debug(...)(fprintf(STD_OUTPUT, "debug - " __VA_ARGS__), fputc('\n', STD_OUTPUT))
#else
#define debug(...)
#endif
#define loop while (1)


#define err_on_val(cval, val, comp, name, func) do { if (cval comp val) {err(name " failed with error: %s", func); return EXIT_FAILURE;} } while (0)

#define SDL_ExitOn(v, val, name) err_on_val(v, val, ==, name, SDL_GetError())
#define SDL_ExitNotOn(v, val, name) err_on_val(v, val, !=, name, SDL_GetError())

#define TTF_ExitOn(v, val, name) err_on_val(v, val, ==, name, TTF_GetError())
#define TTF_ExitNotOn(v, val, name) err_on_val(v, val, !=, name, TTF_GetError())

#define ExitOn(v, val, name) do { if (v == val) {err("exiting: " name); return EXIT_FAILURE;} } while (0)
#define ExitNotOn(v, val, name) do { if (v != val) {err("exiting: " name); return EXIT_FAILURE;} } while (0)


#define SDL_SetRenderDrawColorHex(renderer, hex) SDL_SetRenderDrawColor(renderer, hex >> 16, (hex >> 8) & 0xff, (hex) & 0xff, SDL_ALPHA_OPAQUE)
#define SDL_SetRenderDrawColorColor(renderer, color) SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, SDL_ALPHA_OPAQUE)


void center_rect(SDL_Rect * rect, int w, int h);