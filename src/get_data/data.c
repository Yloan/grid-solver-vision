#define _POSIX_C_SOURCE 200809L

#include "data.h"
#include "network.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define NB_COLUMNS_CSV 785
#define PRINT_EVERY 100000


InfoTraining *init_trainingdata(size_t n) {
	if (n == 0)
		return NULL;

	InfoTraining *i = calloc(1, sizeof(InfoTraining));
	i->images = calloc(n, sizeof(SDL_Surface *));
	i->target = calloc(n, sizeof(Uint8));
	i->n = n;

	return i;
}

void destroy_trainingdata(InfoTraining *infos) {
	if (!infos)
		return;

	for (size_t k = 0; k < infos->n; k++) {
		SDL_FreeSurface(infos->images[k]);
	}
	free(infos->target);
	free(infos->images);
	free(infos);
}

/*
 * Read n images from filename and return a struct
 */
int get_data(size_t n_image, const char *filename, InfoTraining *infos) {
	if (!filename || !infos)
		return 1;

	FILE *file = fopen(filename, "r");
	if (!file)
		return 1;

	char *line = NULL;
	size_t n = 0;

	uint32_t idx = 0;
	while (((getline(&line, &n, file) != -1) && idx < n_image)) {
		Uint8 *format = calloc((NB_COLUMNS_CSV - 1) * 4, sizeof(Uint8));
		if (!format) {
			free(line);
			destroy_trainingdata(infos);
			return 1;
		}
		size_t size_format = 0;

		char *f = strtok(line, ",\n");
		if (!f) {
			free(line); free(format);
			destroy_trainingdata(infos);
			return 1;
		}
		infos->target[idx] = (Uint8)atoi(f); // Char targeted

		char *lum = strtok(NULL, ",\n");
		if (!lum) {
			free(line); free(format);
			destroy_trainingdata(infos);
			return 1;
		}
		Uint8 l = (Uint8)atoi(lum);
		for (size_t _ = 0; _ < 3; _++)
			format[size_format++] = l; // r g & b
		format[size_format++] = 255; // a

		while (lum) {
			lum = strtok(NULL, ",\n");
			if (!lum)
				break;
			Uint8 l = (Uint8)atoi(lum);
			for (size_t _ = 0; _ < 3; _++)
				format[size_format++] = l; // r g & b
			format[size_format++] = 255; // a
		}

		Uint32 *pxls = (Uint32 *)format;
		infos->images[idx] = SDL_CreateRGBSurfaceWithFormat(0, 28, 28, 32, SDL_PIXELFORMAT_RGBA32);
		if (!(infos->images[idx])) {
			printf("%s\n", SDL_GetError());
			free(line); free(format);
			destroy_trainingdata(infos);
			return 1;
		}
		memcpy(infos->images[idx]->pixels, pxls, sizeof(Uint32) * (NB_COLUMNS_CSV - 1));
		free(format);
		if (idx % PRINT_EVERY == 0) {
		    printf("Load %u images.\n", idx);
		}
		idx++;
	}

	printf("All %zu / %zu images has been loaded.\n", n_image, n_image);
	infos->n = idx;
	free(line);
	fclose(file);

	shuffle(infos);
	return 0;
}
