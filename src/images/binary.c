#include "binary.h"
#include <SDL2/SDL_image.h>
#include <err.h>
#include <string.h>
#include<stdio.h>
Solver_Status binarize(SDL_Surface *surface,uint8_t threshold)
{
    if(!surface)
    {
        return STATUS_ARG_SURFACE_MISSING;
    }
    if(surface->format->format!=SDL_PIXELFORMAT_RGBA32)
    {
        return STATUS_INVALID_SURFACE_FORMAT;
    }
    int w = surface->w;
    int h = surface->h;
    int pt = surface->pitch;
    uint8_t *pixels = surface->pixels;
    for(int y=0;y<h;y++)
    {
        uint8_t *row = pixels + y*pt;
        for(int x=0;x<w;x++)
        {
            uint8_t value;
            if(row[0]<threshold)
            {
                value =0;
            }
            else
            {
                value = 255;
            }
            row[0] = value;
            row[1] = value;
            row[2] = value;
            row +=4;
        }
    }
    return STATUS_OK;
}