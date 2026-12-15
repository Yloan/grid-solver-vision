#include "images.h"
#include <SDL2/SDL.h>
#include <stdlib.h>
#include <err.h>

#define MIN_HEIGHT 9
#define MAX_GAP_X 200
#define MAX_GAP_Y 200
#define PRECISION_ALIGNMENT 5
#define MAX_DENSITY 55

int square(int a) {
    return a * a;
}
/*
 * pourcentage of dark pixels in the gray matrix
 */
static int density(int *m, struct Box *b, int w_m)  {
    int f = 0;
    for (int x = b->x; x < b->w + b->x; x++) {
        for (int y = b->y; y < b->h + b->y; y++) {
            f += m[y * w_m + x] == 1;
        }
    }
    return f * 100 / (b->w * b->h);
}

static int is_word(int *m, struct Box *b, int w_m, int h_m) {

    int max_filled = b->w * b->h;
    int f = 0;
    for (int x = b->x; x < b->w + b->x; x++) {
        for (int y = b->y; y < b->h + b->y; y++) {
            f += m[y * w_m + x] == 1;
        }
    }

    return b->h < h_m / 8 && b->w < w_m / 2 && (
        max_filled * 70 <= f * 100// Fill to 70 percent minimum (include)
    ) && b->h >= MIN_HEIGHT && 2 * b->w >= 5 * b->h;
}

/*
 * return 1 if its failed, 0 otherwise
 * Make a box around each group of dark pixels touching each other (a word once dilated):
 *  following the pixels which touch, and not the rows which overlap
 *  a box, a frame around the page doesn't swallow everything inside it
 */
static int find_boxes(const int *m, int w, int h, struct Box **boxes, size_t *size) {
    unsigned char *seen = calloc((size_t)w * h, 1);
    int *stack = malloc((size_t)w * h * sizeof(int));
    if (!seen || !stack) {
        free(seen);
        free(stack);
        return 1;
    }

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (m[y * w + x] != 1 || seen[y * w + x]) continue;

            int min_x = x, max_x = x, min_y = y, max_y = y;
            int top = 0;
            stack[top++] = y * w + x;
            seen[y * w + x] = 1;
            while (top > 0) {
                int p = stack[--top];
                int px = p % w, py = p / w;
                if (px < min_x) min_x = px;
                if (px > max_x) max_x = px;
                if (py < min_y) min_y = py;
                if (py > max_y) max_y = py;

                int next[4] = { p - 1, p + 1, p - w, p + w };
                int ok[4] = { px > 0, px < w - 1, py > 0, py < h - 1 };
                for (int k = 0; k < 4; k++) {
                    if (!ok[k] || m[next[k]] != 1 || seen[next[k]]) continue;
                    seen[next[k]] = 1;
                    stack[top++] = next[k];
                }
            }

            struct Box *tmp = realloc(*boxes, sizeof(struct Box) * (*size + 1));
            if (!tmp) {
                free(seen);
                free(stack);
                return 1;
            }
            *boxes = tmp;
            (*boxes)[(*size)++] = (struct Box){ .x = min_x, .y = min_y,
                .w = max_x - min_x + 1, .h = max_y - min_y + 1 };
        }
    }

    free(seen);
    free(stack);
    return 0;
}

/*
 * return 1 if its failed, 0 otherwise
 * modified words even if its failed
 */
int remove_box(struct Boxes *words, size_t idx) {
    if (!words) return 1;

    size_t i = idx;
    while (i < words->size - 1) {
        words->boxes[i] = words->boxes[i + 1];
        i++;
    }

    (words->size)--;
    struct Box *tmp = realloc(words->boxes, sizeof(struct Box) * words->size);
    if (!tmp) return 1; // realloc failed
    words->boxes = tmp;
    return 0;
}

/*
 * Return the location of the liste of word present in the image:
 */
struct Boxes *locate_wordsToSearch(SDL_Surface *image, SDL_Surface *gray) {
    if (!image || !gray) return NULL;

    int w = image->w, h = image->h;
    Uint32 *pixels = (Uint32 *)image->pixels;

    int *m = malloc(w * h * sizeof(int));
    struct Box *boxes = NULL;
    struct Boxes *words = calloc(1, sizeof(struct Boxes));
    int *m0 = NULL;
    size_t idx_word = 0;
    size_t size_boxes = 0;
    uint8_t treshold = ink_threshold(gray);

    if (!m || !words) goto fail;


    /*
     * We have to made a matrice of 0 and 1 values:
     * 0 if the pixels has a light color
     * 1 otherwise
     */
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Uint32 pixel = *pixels;
            Uint8 r = 0, g = 0, b = 0;
            SDL_GetRGB(pixel, image->format, &r, &g, &b);

            m[y * w + x] = luminance(r, g, b) <= treshold; // set to one every dark pixels
            pixels++;
        }
    }

    /*
     * Ok, now we have to form the rectangles if there is a pseudo-rectangle
     */
    for (int y = 1; y < h - 1; y++) {
        int x = 1;
        for (; x < w - 1; x++) {
            int *p = &m[y * w + x];

            if (*p == 0) {
                if ((m[y * w + x - 1] == 1 &&
                    m[(y - 1) * w + x] == 1 &&
                    m[(y + 1) * w + x - 1] == 1 ) ||
                    (m[y * w + x + 1] == 1 &&
                    m[(y - 1) * w + x] == 1 &&
                    m[(y + 1) * w + x - 1] == 1 )
                ) {
                    *p = 1;
                }
            }
        }
    }

    if (find_boxes(m, w, h, &boxes, &size_boxes) != 0) goto fail;

    if (size_boxes == 0) {
        free(boxes);
        free(m);
        return words; // words->boxes == NULL, words->size == 0
    }

    uint8_t treshold_gray = ink_threshold(gray);
    m0 = malloc(w * h * sizeof(int));
    if (!m0) goto fail;
    Uint32 *gp = (Uint32 *)gray->pixels;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            Uint8 r, g, b;
            SDL_GetRGB(*gp++, gray->format, &r, &g, &b);
            m0[y * w + x] = luminance(r, g, b) <= treshold_gray;
        }
    }

    /*
     * Now locate the word
     */
    words->boxes = calloc(size_boxes, sizeof(struct Box));
    if (!words || !(words->boxes)) goto fail;

    for (size_t n = 0; n < size_boxes; n++) {
        if (is_word(m, &boxes[n], w, h) && density(m0, &boxes[n], w) < MAX_DENSITY) words->boxes[idx_word++] = boxes[n];
    }

    words->size = idx_word;

    if (words->size > 0) {
        int *keep = calloc(words->size, sizeof(int));
        if (!keep) goto fail;
        if (get_words_list(words, &keep) == 1) { free(keep); goto fail; }

        size_t k = 0;
        for (size_t i = 0; i < words->size; i++)
            if (keep[i])
                words->boxes[k++] = words->boxes[i];
        words->size = k;
        free(keep);
    }

    free(boxes);
    free(m);
    free(m0);
    return words;

fail:
    free(m); free(boxes); free(m0);
    if (words) free(words->boxes);
    free(words);
    return NULL;
}
