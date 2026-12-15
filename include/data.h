#ifndef DATA_H
#define DATA_H

#include <stddef.h>
#include <SDL2/SDL.h>

typedef struct {
	SDL_Surface **images;
	Uint8 *target;
	size_t n;
} InfoTraining;

// protos
InfoTraining *init_trainingdata(size_t n);
void destroy_trainingdata(InfoTraining *infos);
int get_data(size_t n_image, const char *filename, InfoTraining *infos);

#endif /* DATA_H */
