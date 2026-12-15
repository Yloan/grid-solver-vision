#include<stdint.h>
#include<stdlib.h>
#include <SDL2/SDL.h>
#include"images.h"

static double projection_score(SDL_Surface *surface)
{
  int w = surface->w;
  int h = surface->h;
  int pitch = surface->pitch;
  uint8_t *pixels =  surface->pixels;
  double sum = 0.0;
  double sum_square = 0.0;
  for(int i=0;i<h;i++)
  {
    uint8_t *row = pixels+i*pitch;
    int black = 0;
    for(int j=0;j<w;j++)
    {
      if(row[j*4] <  128)
      {
        black++;
      }
    }
    sum+=black;
    sum_square+=(double)black * black;
  }
  double mean = sum/h;
  return sum_square/h-mean*mean;
}

Solver_Status detect_skew_angle(SDL_Surface *surface, int max_angle, int *best_angle)
{
  if(!surface || !best_angle)
  {
    return STATUS_ARG_SURFACE_MISSING;
  }
  if(surface->format->format != SDL_PIXELFORMAT_RGBA32)
  {
    return STATUS_INVALID_SURFACE_FORMAT;
  }
  if(max_angle < 0 || max_angle > 45)
  {
    return STATUS_INVALID_SURFACE_FORMAT;
  }
  double best_score = -1.0;
  int detect_angle = 0;
  for(int ang = -max_angle;ang<=max_angle;ang++)
  {
    SDL_Surface *cand = SDL_ConvertSurface(surface,surface->format,0);
    if(!cand)
    {
      return STATUS_OOM;
    }
    Solver_Status status = rotate_surface(&cand,ang);
    if(status !=STATUS_OK)
    {
      SDL_FreeSurface(cand);
      return status;
    }
    double score = projection_score(cand);
    if(score>best_score)
    {
      best_score = score;
      detect_angle = ang;
    }
     SDL_FreeSurface(cand);
  }
  *best_angle = detect_angle;
  return STATUS_OK;
}