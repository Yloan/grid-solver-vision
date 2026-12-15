# Optical Character Recognition

A word search solver written in C. It takes an image of a word search, cleans it,
reads every letter with a neural network written from scratch, and finds the words.

## Team

Group project by four students at EPITA.

- **Yloan Doumeix--Ballester**: neural network written from scratch (learning, softmax, saving), training data and letter normalisation, word list detection and letter extraction, file picker.
- **Yanice**: graphical interface, grid detection and cell extraction (with or without grid lines), image rotation, contrast, processing pipeline, first version of the solver.
- **Quentin Payen**: command-line interfaces, solver and its search in eight directions, improvements to the word list detection.
- **Mary-Bruny**: automatic detection of the rotation angle, image binarization, consolidation of the pre-processing steps.

## Dependencies

SDL2, SDL2_image, SDL2_ttf, GTK 3 and `pkg-config`.

## Build

```sh
make all      # all targets
make gui      # graphical interface
make image    # image processing: grid detection, letter splitting, word detection
make network  # XNOR neural network: (!A && !B) || (A && B)
make solver   # word finder in a grid of characters
```

## Graphical interface

```sh
./build/ui
```

Run it from the root of the project, so that it finds `network.net` (the trained network).
Sample images are in `images_examples/`.

## Solver

Finds the coordinates of a word in a grid of characters.

```
usage: ./solver <file> <word>
file: file on the system containing a grid of characters
word: the word to search in that grid
```

## Image

Processes an image and exports the letters of the grid, as well as the letters of the words to find.

```
usage: ./build/image <file> [angle]
file: the input image
angle: integer rotation angle in degrees (default 0)
```

Outputs are in `out/filename/` (filename without its extension).

## Neural network (XNOR)

```
usage: ./build/xnor [A B] [options]
A B: inputs for XNOR; provide both or neither (default: 0 1)
```

The network is trained on each run before evaluating the inputs.

```
-d: display the network in an SDL window (ESC to quit)
-p: print the network structure
--precision N: hover tolerance in pixels, used with -d (default 5, N >= 0)
--perf: print the success rate on the XNOR training set
--truth-table: print the results for all four XNOR input pairs
--entertainment-iterations N: training epochs (default 1000, N > 0)
-h: show help and exit
```
