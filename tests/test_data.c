#include "data.h"
#include "images.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <sys/stat.h>

int main(void) {
	InfoTraining *data = init_trainingdata(3);
	if (!data) {
		printf("Couldn't load image.\n");
		return 1;
	}

	if (get_data(3, "data_training/A_Z Handwritten Data.csv", data) != 0) {
		fprintf(stderr, "Error: Couldn't open file 'data_training/A_Z Handwritten Data.csv'\n");
		destroy_trainingdata(data);
		return 1;
	}

	mkdir("out", 0777);
	mkdir("out/tmp_handwritten_examples", 0777);

	char path[128];
	for (size_t k = 0; k < data->n; k++) {
		snprintf(path, sizeof(path), "out/tmp_handwritten_examples/letter_%zu.png", k);
		save_image(data->images[k], path, "png");
		printf("Saved %s (target: %u -> '%c')\n", path, data->target[k], 'A' + data->target[k]);
	}

	destroy_trainingdata(data);
	return 0;
}
