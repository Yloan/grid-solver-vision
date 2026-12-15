#include "network.h"
#include <stdio.h>

int save_network(network *net, const char *filename) {
    if (!net || !filename)
        return 1;

    FILE *file = fopen(filename, "wb");
    if (!file) {
        fprintf(stderr, "Cannot write into '%s'.", filename);
        return 1;
    }

    fwrite(&net->nbLayers, sizeof(size_t), 1, file);
    for (size_t l = 0; l < net->nbLayers; l++) {
        layer *cur_l = &net->layers[l];
        fwrite(&cur_l->neurons_size, sizeof(size_t), 1, file);

        for (size_t k = 0; k < cur_l->neurons_size; k++) {
            neuron *n = &cur_l->layer[k];
            fwrite(&n->size, sizeof(size_t), 1, file);
            fwrite(n->weights, sizeof(double), n->size, file);
            fwrite(&n->biais, sizeof(double), 1, file);
        }
    }

    fclose(file);
    return 0;
}

int load_network(network *net, const char *filename) {
    if (!filename || !net)
        return 1;

    int ok = 0;
    FILE *file = fopen(filename, "rb");
    if (!file)
        goto end;

    size_t nbLayers = 0;
    if (fread(&nbLayers, sizeof(size_t), 1, file) != 1 || nbLayers != net->nbLayers)
        goto end;

    for (size_t l = 0; l < net->nbLayers; l++) {
        layer *cur_l = &net->layers[l];
        size_t neurons_size = 0;
        if (fread(&neurons_size, sizeof(size_t), 1, file) != 1 || neurons_size != cur_l->neurons_size)
            goto end;

        for (size_t k = 0; k < cur_l->neurons_size; k++) {
            neuron *n = &cur_l->layer[k];
            size_t size = 0;
            if (fread(&size, sizeof(size_t), 1, file) != 1 || size != n->size ||
                fread(n->weights, sizeof(double), n->size, file) != n->size ||
                fread(&n->biais, sizeof(double), 1, file) != 1
            )
                goto end;
        }
    }
    ok = 1;

end:
    if (!ok)
        fprintf(stderr, "Error during the loading of the network by the file '%s'.\n", filename);
    if (file)
        fclose(file);
    return ok ? 0 : 1;
}
