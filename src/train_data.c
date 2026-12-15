#define _POSIX_C_SOURCE 200809L

#include "data.h"
#include "images.h"
#include "network.h"
#include "normalize.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FLAG_TRAINING "--training"
#define FLAG_PERF "--perf"
#define FLAG_LOAD_NETWORK "--load-network"
#define FLAG_ONE_TEST_NETWORK "--test-network"

#define LEARNING_RATE 0.05
#define PRINT_EVERY 100000

#define DATASET_PATH "data_training/A_Z Handwritten Data.csv"
#define FONTS_PATH "data_training/fonts.csv"
#define MODEL_PATH "network.net"
#define NB_TRAIN 372450
#define NB_FONTS 200000
#define NB_PERF 370000
#define EPOCHS 20
#define MAX_HANDWRITTEN_PER_CLASS 4000
#define VALIDATION_RATIO 0.05

typedef struct {
  char *path;
  int target;
} one_test;

static void shuffle_dataset(double *inputs, double *targets, size_t n,
                            size_t in_size, size_t out_size) {
  double tmp_in[784];
  double tmp_tar[26];

  for (size_t i = n - 1; i > 0; i--) {
    size_t j = (size_t)rand() % (i + 1);
    if (i == j)
      continue;

    memcpy(tmp_in, inputs + i * in_size, in_size * sizeof(double));
    memcpy(inputs + i * in_size, inputs + j * in_size,
           in_size * sizeof(double));
    memcpy(inputs + j * in_size, tmp_in, in_size * sizeof(double));

    memcpy(tmp_tar, targets + i * out_size, out_size * sizeof(double));
    memcpy(targets + i * out_size, targets + j * out_size,
           out_size * sizeof(double));
    memcpy(targets + j * out_size, tmp_tar, out_size * sizeof(double));
  }
}

static size_t get_max_pos(const double *arr, size_t n) {
  if (!arr || n == 0)
    return 0;
  size_t max_idx = 0;
  double max_val = arr[0];
  for (size_t i = 1; i < n; i++) {
    if (arr[i] > max_val) {
      max_val = arr[i];
      max_idx = i;
    }
  }
  return max_idx;
}

int main(int argc, char *argv[]) {
  if (argc < 2) {
    printf("Usage: %s [%s] [%s] [%s]\n", argv[0], FLAG_LOAD_NETWORK,
           FLAG_TRAINING, FLAG_PERF);
    return 0;
  }

  size_t sizes_layers[] = {784, 256, 26};
  network *net = make_network(sizes_layers, 2);
  if (!net)
    return 1;

  int do_load = 0;
  int do_train = 0;
  int do_perf = 0;
  int do_one_test = 0;
  one_test one_test = {.path = NULL, .target = -1};

  for (int k = 1; k < argc; k++) {
    if (strcmp(argv[k], FLAG_LOAD_NETWORK) == 0)
      do_load = 1;
    else if (strcmp(argv[k], FLAG_TRAINING) == 0)
      do_train = 1;
    else if (strcmp(argv[k], FLAG_PERF) == 0)
      do_perf = 1;
    else if (strcmp(argv[k], FLAG_ONE_TEST_NETWORK) == 0) {
      one_test.path = k + 1 < argc ? strdup(argv[k + 1]) : NULL;
      one_test.target = k + 2 < argc ? atoi(argv[k + 2]) : -1;
      do_one_test = 1;
    }
  }

  if (do_load) {
    if (load_network(net, MODEL_PATH) != 0) {
      fprintf(stderr, "Failed to load network from %s\n", MODEL_PATH);
      destroy_network(net);
      return 1;
    }
    printf("Network successfully loaded from %s.\n", MODEL_PATH);
  }

  if (do_train) {
    InfoTraining *hand = init_trainingdata(NB_TRAIN);
    if (!hand || get_data(NB_TRAIN, DATASET_PATH, hand) != 0) {
      fprintf(stderr, "Failed to load dataset from %s\n", DATASET_PATH);
      destroy_network(net);
      return 1;
    }
    InfoTraining *fonts = init_trainingdata(NB_FONTS);
    if (!fonts || get_data(NB_FONTS, FONTS_PATH, fonts) != 0) {
      fprintf(stderr,
              "Failed to load %s: generate it first with `make gen_fonts`\n",
              FONTS_PATH);
      destroy_trainingdata(hand);
      destroy_network(net);
      return 1;
    }
    printf("Loaded %zu handwritten and %zu printed images.\n", hand->n,
           fonts->n);

    size_t total = hand->n + fonts->n;
    double *inputs = malloc(total * 784 * sizeof(double));
    double *targets = calloc(total * 26, sizeof(double));
    if (!inputs || !targets) {
      fprintf(stderr,
              "Failed to allocate memory for training inputs/targets\n");
      free(inputs);
      free(targets);
      destroy_trainingdata(hand);
      destroy_trainingdata(fonts);
      destroy_network(net);
      return 1;
    }

    size_t n = 0;
    size_t per_class[26] = {0};
    InfoTraining *sets[] = {hand, fonts};
    for (size_t s = 0; s < 2; s++) {
      for (size_t i = 0; i < sets[s]->n; i++) {
        Uint8 t = sets[s]->target[i];
        if (t >= 26)
          continue;
        if (sets[s] == hand && per_class[t]++ >= MAX_HANDWRITTEN_PER_CLASS)
          continue;
        Uint32 *px = (Uint32 *)sets[s]->images[i]->pixels;
        for (int p = 0; p < 784; p++)
          inputs[n * 784 + p] = (px[p] & 0xFF) / 255.;
        targets[n * 26 + t] = 1.;
        n++;
      }
    }
    destroy_trainingdata(hand);
    destroy_trainingdata(fonts);

    shuffle_dataset(inputs, targets, n, 784, 26);
    size_t n_valid = (size_t)(n * VALIDATION_RATIO);
    size_t n_train = n - n_valid;
    double *v_inputs = inputs + n_train * 784;
    double *v_targets = targets + n_train * 26;
    printf("Training on %zu images, validating on %zu.\n", n_train, n_valid);

    double lr = LEARNING_RATE;
    for (size_t e = 0; e < EPOCHS; e++) {
      shuffle_dataset(inputs, targets, n_train, 784, 26);
      printf("Epoch %zu (lr %.4f) | ", e + 1, lr);
      if (training(net, inputs, targets, 1, 784, 26, n_train, lr, NULL) != 0)
        break;

      size_t ok = 0;
      for (size_t i = 0; i < n_valid; i++) {
        double *out = forward(net, v_inputs + i * 784, 784);
        if (!out)
          continue;
        if (v_targets[i * 26 + get_max_pos(out, 26)] > 0.5)
          ok++;
        free(out);
      }
      printf("  validation accuracy: %.2f%%\n",
             n_valid ? 100. * ok / n_valid : 0.);

      save_network(net, MODEL_PATH);
      lr *= 0.9;
    }

    free(inputs);
    free(targets);
  }

  if (do_perf) {
    InfoTraining *data = init_trainingdata(NB_PERF);
    if (!data || get_data(NB_PERF, DATASET_PATH, data) != 0) {
      fprintf(stderr, "Failed to load dataset from %s\n", DATASET_PATH);
      destroy_trainingdata(data);
      destroy_network(net);
      return 1;
    }
    printf("Loaded %zu images for performance evaluation.\n", data->n);

    size_t success = 0;
    for (size_t i = 0; i < data->n; i++) {
      double in[784];
      Uint32 *px = (Uint32 *)data->images[i]->pixels;
      for (int p = 0; p < 784; p++)
        in[p] = (px[p] & 0xFF) / 255.;

      double *out = forward(net, in, 784);
      if (out) {
        size_t c = get_max_pos(out, 26);
        if (data->target[i] == c)
          success++;
        free(out);
      }
    }

    if (data->n > 0) {
      double rate = ((double)success / (double)data->n) * 100.;
      printf("Success rate for the network -> %.5f%%.\n", rate);
    }
    destroy_trainingdata(data);
  }

  if (do_one_test) {
    if (!(one_test.path)) {
      destroy_network(net);
      printf("You need to specify the image/root for the test.\n");
      return 1;
    }
    SDL_Surface *let = load_image(one_test.path);
    if (!let) {
      fprintf(stderr, "Failed to load image %s\n", one_test.path);
      free(one_test.path);
      destroy_network(net);
      return 1;
    }
    double in[784];
    int norm_err = normalize_letter(let, in);
    SDL_FreeSurface(let);
    if (norm_err != 0) {
      fprintf(stderr, "Failed to normalize image %s\n", one_test.path);
      free(one_test.path);
      destroy_network(net);
      return 1;
    }

    double *res = forward(net, in, 784);
    if (!res) {
      free(one_test.path);
      destroy_network(net);
      return 1;
    }

    size_t pred = get_max_pos(res, 26);
    printf("Prediction: %c (index %zu, confidence %.2f%%)\n",
           (char)('A' + pred), pred, res[pred] * 100.);
    if (one_test.target >= 0)
      printf("Expected: %c (index %d)\n", 'A' + one_test.target,
             one_test.target);
    free(res);
    free(one_test.path);
  }

  destroy_network(net);
  return 0;
}
