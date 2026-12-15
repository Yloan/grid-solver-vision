#include "errors.h"
#include "images.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define BPP 4

#define DEFINE_MAT_MULT(name, M, P, N)                                         \
  static inline void name(double (*restrict out)[N], double (*restrict a)[P],  \
                          double (*restrict b)[N]) {                           \
    for (int i = 0; i < (M); i++) {                                            \
      for (int j = 0; j < (N); j++)                                            \
        out[i][j] = 0.0;                                                       \
      for (int k = 0; k < (P); k++) {                                          \
        const double aik = a[i][k];                                            \
        for (int j = 0; j < (N); j++)                                          \
          out[i][j] += aik * b[k][j];                                          \
      }                                                                        \
    }                                                                          \
  }

DEFINE_MAT_MULT(mat_mult_2x2_2x1, 2, 2, 1)

static inline uint32_t bilinear_interpolation(uint8_t p_00, uint8_t p_10,
                                              uint8_t p_01, uint8_t p_11,
                                              double dx, double dy) {
  return (1 - dx) * (1 - dy) * p_00 + dx * (1 - dy) * p_10 +
         dy * (1 - dx) * p_01 + dx * dy * p_11 + 0.5;
}

/**
 * rotates a surface by `angle`
 *
 * can flip in place or not
 */
Solver_Status rotate_surface(SDL_Surface **surface, int32_t angle) {

  if (surface == NULL || *surface == NULL)
    return STATUS_ARG_SURFACE_MISSING;
  if ((*surface)->format->format != SDL_PIXELFORMAT_RGBA32) return STATUS_INVALID_SURFACE_FORMAT;

  angle = (angle % 360 + 360) % 360;
  if (angle == 0)
    return STATUS_OK;

  SDL_Surface *s = *surface;
  uint8_t *pixels = s->pixels;

  if (angle == 180) { /* flip */

    uint8_t buffer[64];
    for (int r = 0; r < s->h / 2; r++) {
        uint8_t *src = pixels + r * s->pitch;
        uint8_t *dst = pixels + (s->h - r - 1) * s->pitch + (s->w - 1) * 4;
        for (int c = 0; c < s->w; c++) {
            memcpy(buffer, dst, 4);
            memcpy(dst, src, 4);
            memcpy(src, buffer, 4);
            src += 4;
            dst -= 4;
        }
    }

    if (s->h % 2 == 1) {
      uint8_t buffer[64];
      uint8_t *src = pixels + (s->h / 2) * s->pitch;
      uint8_t *dst = src + (s->w - 1) * BPP;

      for (int c = 0; c < s->w / 2; c++) {
        memcpy(buffer, dst, BPP);
        memcpy(dst, src, BPP);
        memcpy(src, buffer, BPP);

        src += BPP;
        dst -= BPP;
      }
    }
  } else if (angle == 90) {
    SDL_Surface *new = SDL_CreateRGBSurfaceWithFormat(
        0, s->h, s->w, s->format->BitsPerPixel, s->format->format);
    if (!new) {
      return STATUS_OOM;
    }
    for (int row = 0; row < s->h; row++) {
      uint8_t *src = (uint8_t *)s->pixels + s->pitch * row;
      uint8_t *dst = (s->h - 1 - row) * BPP + (uint8_t *)new->pixels;
      for (int col = 0; col < s->w; col++) {
        memcpy(dst, src, BPP);
        src += BPP;
        dst += new->pitch;
      }
    }
    SDL_FreeSurface(s);
    *surface = new;
  } else if (angle == 270) {
    SDL_Surface *new = SDL_CreateRGBSurfaceWithFormat(
        0, s->h, s->w, s->format->BitsPerPixel, s->format->format);
    if (!new) {
      return STATUS_OOM;
    }
    for (int row = 0; row < s->h; row++) {
      uint8_t *src = (uint8_t *)s->pixels + s->pitch * row;
      uint8_t *dst =
          (uint8_t *)new->pixels + new->pitch * (new->h - 1) + row * BPP;
      for (int col = 0; col < s->w; col++) {
        memcpy(dst, src, BPP);
        src += BPP;
        dst -= new->pitch;
      }
    }
    SDL_FreeSurface(s);
    *surface = new;
  } else {
    double theta = (angle * M_PI) / 180;
    int new_height = ceil(fabs(cos(theta)) * s->h + s->w * fabs(sin(theta)));
    int new_width = ceil(fabs(cos(theta)) * s->w + s->h * fabs(sin(theta)));

    SDL_Surface *new = SDL_CreateRGBSurfaceWithFormat(
        0, new_width, new_height, BPP * 8, SDL_PIXELFORMAT_RGBA32);
    if (!new)
      return STATUS_OOM;

    double rotation[2][2] = {{cos(theta), sin(theta)},
                             {-sin(theta), cos(theta)}};

    double o_c_col = (double)s->w / 2;
    double o_c_row = (double)s->h / 2;

    double n_c_col = (double)new_width / 2;
    double n_c_row = (double)new_height / 2;

    double out[2][1] = {0};
    int fill = SDL_MapRGB(s->format, 255, 255, 255);
    for (int row = 0; row < new_height; row++) {
      double cords[2][1] = {{0}, {row - n_c_row + 0.5}};
      for (int col = 0; col < new_width; col++) {
        cords[0][0] = col - n_c_col + 0.5;

        mat_mult_2x2_2x1(out, rotation, cords);

        double fx = out[0][0] + o_c_col - 0.5;
        double fy = out[1][0] + o_c_row - 0.5;

        if (fx < -0.5 || fy < -0.5 || fx >= s->w - 0.5 || fy >= s->h - 0.5) {
          memcpy((uint8_t *)new->pixels + (size_t)row * new->pitch +
                     col * BPP,
                 &fill, BPP);
        } else {
          int x = (int)floor(fx); /* -1 .. w-1 here */
          int y = (int)floor(fy);
          double dx = fx - x;
          double dy = fy - y;

          int x_00 = x < 0 ? 0 : x;
          int y_00 = y < 0 ? 0 : y;

          int x_01 = x < 0 ? 0 : x;
          ;
          int y_01 = y + 1 > s->h - 1 ? s->h - 1 : y + 1;

          int x_10 = x + 1 > s->w - 1 ? s->w - 1 : x + 1;
          int y_10 = y < 0 ? 0 : y;

          int x_11 = x + 1 > s->w - 1 ? s->w - 1 : x + 1;
          int y_11 = y + 1 > s->h - 1 ? s->h - 1 : y + 1;

#define get_pixel(x, y) *(uint32_t *)(pixels + s->pitch * (y) + (x) * BPP)

          uint8_t r_00;
          uint8_t g_00;
          uint8_t b_00;

          uint8_t r_10;
          uint8_t g_10;
          uint8_t b_10;

          uint8_t r_01;
          uint8_t g_01;
          uint8_t b_01;

          uint8_t r_11;
          uint8_t g_11;
          uint8_t b_11;

          SDL_GetRGB(get_pixel(x_00, y_00), s->format, &r_00, &g_00, &b_00);
          SDL_GetRGB(get_pixel(x_10, y_10), s->format, &r_10, &g_10, &b_10);
          SDL_GetRGB(get_pixel(x_01, y_01), s->format, &r_01, &g_01, &b_01);
          SDL_GetRGB(get_pixel(x_11, y_11), s->format, &r_11, &g_11, &b_11);

#undef get_pixel

          uint8_t r = bilinear_interpolation(r_00, r_10, r_01, r_11, dx, dy);
          uint8_t g = bilinear_interpolation(g_00, g_10, g_01, g_11, dx, dy);
          uint8_t b = bilinear_interpolation(b_00, b_10, b_01, b_11, dx, dy);

          uint32_t pixel = SDL_MapRGB(new->format, r, g, b);
          memcpy((uint8_t *)new->pixels + (row * new->pitch) +
                     col * BPP,
                 &pixel, BPP);
        }
      }
    }

    SDL_FreeSurface(s);
    *surface = new;
  }

  return STATUS_OK;
}