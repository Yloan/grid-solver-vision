#include "images.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <err.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int ink_in_column(const int *m, int w, struct Box cb, int x) {
    int n = 0;
    for (int y = cb.y; y < cb.y + cb.h; y++) n += m[y * w + x] != 0;
    return n;
}

struct letter_metrics {
    int letter_w;
    int stroke;
    int hi;
    int mid_top;
    int mid_bottom;
};

static int has_tall_stroke(const int *m, int w, struct Box cb, int x0, int x1, int hi) {
    for (int x = x0; x <= x1; x++) {
        int first = -1, last = -1;
        for (int y = cb.y; y < cb.y + cb.h; y++) {
            if (!m[y * w + x]) continue;
            if (first < 0) first = y;
            last = y;
        }
        if (first >= 0 && (last - first + 1) * 2 >= hi) return 1;
    }
    return 0;
}

static int cut_cost(const int *m, int w, struct Box cb, int x, const struct letter_metrics *lm) {
    int cost = 0;
    for (int y = cb.y; y < cb.y + cb.h; y++) {
        if (!m[y * w + x - 1]) continue;
        int touch = m[y * w + x]
            || (y > cb.y && m[(y - 1) * w + x])
            || (y + 1 < cb.y + cb.h && m[(y + 1) * w + x]);
        if (touch) cost += (y > lm->mid_top && y < lm->mid_bottom) ? 3 : 1;
    }
    return cost;
}

static int odd_width(int width, const struct letter_metrics *lm) {
    if (width * 2 >= lm->hi * 3) return 0;
    return width * 10 < lm->letter_w * 6 || width * 10 > lm->letter_w * 13;
}

static void split_span(const int *m, int w, struct Box cb, struct span c,
                       const struct letter_metrics *lm, struct span *out, size_t *n_out) {
    int width = c.max_x - c.min_x + 1;
    if (lm->letter_w <= 0 || width * 10 <= lm->letter_w * 13) {
        out[(*n_out)++] = c;
        return;
    }

    int forced = width * 2 >= lm->hi * 3;
    int min_part = lm->letter_w / 2 > 1 ? lm->letter_w / 2 : 1;
    int limit = lm->stroke > 2 ? lm->stroke : 2;

    int nb_expected = (width + lm->letter_w / 2) / lm->letter_w;
    if (nb_expected < 2) nb_expected = 2;
    int ideal = c.min_x + width / nb_expected;

    int best = -1, best_cost = INT_MAX, best_odd = INT_MAX, best_ink = INT_MAX, best_dist = INT_MAX;
    for (int x = c.min_x + min_part; x <= c.max_x - min_part + 1; x++) {
        int cost = cut_cost(m, w, cb, x, lm);
        int ink_l = ink_in_column(m, w, cb, x - 1), ink_r = ink_in_column(m, w, cb, x);
        int ink = ink_l < ink_r ? ink_l : ink_r;
        if (!forced && (cost >= limit || ink >= limit || !has_tall_stroke(m, w, cb, c.min_x, x - 1, lm->hi)
            || !has_tall_stroke(m, w, cb, x, c.max_x, lm->hi)))
            continue;

        int odd = odd_width(x - c.min_x, lm) + odd_width(c.max_x - x + 1, lm);
        int dist = abs(x - ideal);
        if (cost != best_cost ? cost < best_cost : odd != best_odd ? odd < best_odd
                : ink != best_ink ? ink < best_ink
                    : dist < best_dist) {
            best = x;
            best_cost = cost;
            best_odd = odd;
            best_ink = ink;
            best_dist = dist;
        }
    }

    if (best < 0) {
        out[(*n_out)++] = c;
        return;
    }

    struct span left = c, right = c;
    left.max_x = best - 1;
    right.min_x = best;
    split_span(m, w, cb, left, lm, out, n_out);
    split_span(m, w, cb, right, lm, out, n_out);
}

int save_box_in_root(SDL_Surface *image, struct Box b, const char *root, size_t index_letter, size_t index_word) {

    if (b.w <= 0 || b.h <= 0) return -1;
    SDL_Surface *box = SDL_CreateRGBSurfaceWithFormat(0, b.w, b.h, 32, SDL_PIXELFORMAT_RGBA32);
    if (!box) return -1;
    SDL_Rect rect = { .x = b.x, .y = b.y, .w = b.w, .h = b.h };

    if (SDL_BlitSurface(image, &rect, box, NULL) != 0) {
        SDL_FreeSurface(box);
        return -1;
    }

    if (mkdir(root, 0755) != 0 && errno != EEXIST) {
        SDL_FreeSurface(box);
        return -1;
    }

    char dir[4096];
    snprintf(dir, 4096, "%s/word_%zu", root, index_word);
    if (mkdir(dir, 0755) != 0 && errno != EEXIST) {
        SDL_FreeSurface(box);
        return -1;
    }

    char path[4096];
    snprintf(path, 4096, "%s/word_%zu/letter_%zu.png", root, index_word, index_letter);

    int res = IMG_SavePNG(box, path);
    SDL_FreeSurface(box);
    return res;

}

static int compare_ints(const void *a, const void *b) {
    return *(const int *)a - *(const int *)b;
}

/*
 * width of the strokes of the letters: the median length of the horizontal runs of ink in the word box
 */
static int stroke_width(const int *m, int w, struct Box cb, int *hist) {
    int runs = 0;
    for (int len = 0; len <= cb.w; len++) hist[len] = 0;
    for (int y = cb.y; y < cb.y + cb.h; y++) {
        int len = 0;
        for (int x = cb.x; x <= cb.x + cb.w; x++) {
            if (x < cb.x + cb.w && m[y * w + x]) {
                len++;
            } else if (len > 0) {
                hist[len]++;
                runs++;
                len = 0;
            }
        }
    }
    int seen = 0;
    for (int len = 1; len <= cb.w; len++) {
        seen += hist[len];
        if (seen * 2 >= runs) return len;
    }
    return 1;
}

int parse_words(SDL_Surface *image, SDL_Surface *out_image, struct Boxes *words, const char *root) {
    if (!image || !words || !root) {
        errx(1, "Bad arguments.\n");
    }

    int *stack = NULL;
    struct span *comps = NULL;
    int *m = calloc(image->w * image->h, sizeof(int));
    if (!m) goto fail;

    int threshold = ink_threshold(image);
    for (size_t i = 0; i < words->size; i++) {
        struct Box cb = words->boxes[i];
        if (cb.w <= 0 || cb.h <= 0) continue;

        for (int y = cb.y; y < cb.y + cb.h; y++) {
            Uint8 *row = (Uint8 *)image->pixels + (size_t)y * image->pitch;
            for (int x = cb.x; x < cb.x + cb.w; x++) {
                m[y * image->w + x] = row[4 * x + 1] <= threshold;
            }
        }

        // height of the letter
        int top = cb.y + cb.h, bottom = cb.y - 1;
        for (int y = cb.y; y < cb.y + cb.h; y++){
            for (int x = cb.x; x < cb.x + cb.w; x++) {
                if (m[y * image->w + x]) {
                    if (y < top) top = y;
                    if (y > bottom) bottom = y;
                }
            }
        }
        int hi = bottom - top + 1;
        if (hi < 1) continue;

        size_t area = (size_t)cb.w * cb.h;
        int *new_stack = realloc(stack, (area + cb.w + 1) * sizeof(int));
        if (!new_stack) goto fail;
        stack = new_stack;
        struct span *new_comps = realloc(comps, (area + cb.w) * sizeof(struct span));
        if (!new_comps) goto fail;
        comps = new_comps;

        size_t n = find_words_components(m, image->w, cb, stack, comps);
        qsort(comps, n, sizeof(struct span), compare_spans);

        size_t kept = n;

        int pad = hi / 7 > 1 ? hi / 7 : 1;
        for (size_t k = 0; k < kept; k++) {
            if (!is_short(comps[k], hi)) continue;

            int best_gap = INT_MAX;
            size_t best = 0;
            for (size_t j = 0; j < kept; j++) {
                if (is_short(comps[j], hi)) continue;
                int gap = comps[j].min_x > comps[k].max_x
                    ? comps[j].min_x - comps[k].max_x - 1
                    : comps[k].min_x - comps[j].max_x - 1;
                if (gap < best_gap) {
                    best_gap = gap;
                    best = j;
                }
            }
            if (best_gap <= pad) merge_span(&comps[best], comps[k]);
        }
        size_t nb = 0;
        for (size_t k = 0; k < kept; k++)
            if (!is_short(comps[k], hi)) comps[nb++] = comps[k];
        qsort(comps, nb, sizeof(struct span), compare_spans);

        kept = 0;
        for (size_t k = 0; k < nb; k++) {
            struct span c = comps[k];
            if (kept > 0) {
                struct span *prev = &comps[kept - 1];
                int overlap = prev->max_x - c.min_x + 1;
                int narrower = prev->max_x - prev->min_x < c.max_x - c.min_x
                    ? prev->max_x - prev->min_x + 1 : c.max_x - c.min_x + 1;
                if (overlap * 2 >= narrower) {
                    merge_span(prev, c);
                    continue;
                }
            }
            comps[kept++] = c;
        }

        int stroke = stroke_width(m, image->w, cb, stack);
        nb = 0;
        for (size_t k = 0; k < kept; k++) {
            int h = comps[k].max_y - comps[k].min_y + 1;
            if (comps[k].count * 2 >= stroke * h) comps[nb++] = comps[k];
        }
        kept = nb;

        for (size_t k = 0; k < kept; k++) stack[k] = comps[k].max_x - comps[k].min_x + 1;
        qsort(stack, kept, sizeof(int), compare_ints);
        int letter_w = kept > 0 ? stack[kept / 2] : 0;
        if (letter_w > hi) letter_w = hi;
        struct span *letters = comps + kept;
        size_t nb_letters = 0;
        struct letter_metrics lm = {
            .letter_w = letter_w, .stroke = stroke, .hi = hi,
            .mid_top = top + hi / 4, .mid_bottom = bottom - hi / 4
        };
        for (size_t k = 0; k < kept; k++)
            split_span(m, image->w, cb, comps[k], &lm, letters, &nb_letters);
        if (nb_letters == 0) continue;

        // the border between two letters is in the middle of the space between them
        int left = letters[0].min_x - pad;
        if (left < cb.x) left = cb.x;
        for (size_t k = 0; k < nb_letters; k++) {
            int right;
            if (k + 1 < nb_letters) {
                right = (letters[k].max_x + 1 + letters[k + 1].min_x) / 2;
            } else {
                right = letters[k].max_x + 1 + pad;
                if (right > cb.x + cb.w) right = cb.x + cb.w;
            }

            struct Box l = {.x = left, .y = cb.y, .w = right - left, .h = cb.h};
            if (save_box_in_root(out_image, l, root, k + 1, i) != 0) goto fail;
            left = right;
        }
    }

    free(stack);
    free(comps);
    free(m);
    return 0;

fail:
    free(stack);
    free(comps);
    free(m);
    errx(1, "Word's parsing failed.\n");
}
