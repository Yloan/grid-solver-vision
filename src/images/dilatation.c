#include "images.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>


void dilatation(SDL_Surface *i, int size_chunk_x, int size_chunk_y) {

	if (!i || size_chunk_x <= 0) return;
	if (size_chunk_y <= 0) size_chunk_y = 1;

	if (i->format->BytesPerPixel != 4) return; // 32 bits pixels only

	int size_window_x = 2 * size_chunk_x + 1;
	int size_window_y = 2 * size_chunk_y + 1;
	if (i->w < size_window_x || i->h < size_window_y) return;

	int pitch = i->pitch / 4;

	Uint32 *pixels = (Uint32 *)i->pixels;

	// Copy
	Uint32 *copy = malloc(i->pitch * i->h);
	if (!copy) return;
	memcpy(copy, pixels, i->pitch * i->h);

	Uint32 *cur_pixel = copy + (pitch * size_chunk_y) + size_chunk_x;
	Uint32 *end_pixel = copy + (pitch * (i->h - size_chunk_y)) + size_chunk_x;
	Uint32 *beg_chunk_pixel = copy; // The first one

	int col = size_chunk_x; // Current column of cur_pixel

	while (cur_pixel != end_pixel) {

		Uint8 cu_r = 0, cu_g = 0, cu_b = 0;
		SDL_GetRGB(*cur_pixel, i->format, &cu_r, &cu_g, &cu_b); // Get eh rgb color of the current pixel
		Uint32 cur_luminance = luminance(cu_r, cu_g, cu_b);

		// And compare it to the ones who's around it
		for (int x = 0; x < size_window_y; x++) {
			for (int y = 0; y < size_window_x; y++) {
				Uint32 *cmp_pixel = beg_chunk_pixel + y + pitch * x;

				Uint8 co_r = 0, co_g = 0, co_b = 0;
				SDL_GetRGB(*cmp_pixel, i->format, &co_r, &co_g, &co_b); // Get eh rgb color of the compared pixel

				// Then compare and get the darkest
				Uint32 cmp_luminance = luminance(co_r, co_g, co_b);
				if (cmp_luminance < cur_luminance) {
					cur_luminance = cmp_luminance;
					cu_r = co_r;
					cu_g = co_g;
					cu_b = co_b;
				}
			}
		}

		pixels[cur_pixel - copy] = SDL_MapRGB(i->format, cu_r, cu_g, cu_b);

		cur_pixel++;
		beg_chunk_pixel++;
		col++;

		if (col == i->w - size_chunk_x) {
			cur_pixel += pitch - (i->w - 2 * size_chunk_x);
			beg_chunk_pixel += pitch - (i->w - 2 * size_chunk_x);
			col = size_chunk_x;
		}
	}

	free(copy);
}
