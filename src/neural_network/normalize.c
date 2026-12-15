#include "normalize.h"
#include "images.h"

#include <SDL2/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SIZE 28
#define BOX 20
#define MEDIAN_RADIUS 1
#define MAX_SPECKS 5
#define EDGE_DIST 2
#define LINE_RATIO 8
#define LINE_GAP_SEARCH 2

static int clean_bord(unsigned char *mask, int w, int h) {
    if (!mask || w <= 0 || h <= 0)
        return 1;

    int res = 1;
    int total = w * h;
    int *m = malloc(total * sizeof(int));
    int *stack = malloc(total * sizeof(int));
    struct span *comps = malloc(total * sizeof(struct span));

    int *pixels_center = NULL;
    unsigned char *can_be_removed = NULL;
    if (!m || !stack || !comps)
        goto end;

    for (int i = 0; i < total; i++)
        m[i] = mask[i] ? 1 : 0;

    struct Box cb = {0, 0, w, h};
    size_t n = find_words_components(m, w, cb, stack, comps);
    if (n <= 1) {
        res = 0;
        goto end;
    }

    pixels_center = calloc(n, sizeof(int));
    can_be_removed = calloc(n, sizeof(unsigned char));
    if (!pixels_center || !can_be_removed)
        goto end;

    int margin = (w < h ? w : h) / 8;
    if (margin < 2)
        margin = 2;

    // Count how many pixels of each component are in the center
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {

            int id = m[y * w + x];
            if (id < 2)
                continue;

            size_t k = (size_t)(id - 2);
            if (x >= margin && x < w - margin && y >= margin && y < h - margin)
                pixels_center[k]++;
        }
    }

    int max_pixels_center = 0;
    for (size_t k = 0; k < n; k++) {
        if (pixels_center[k] > max_pixels_center)
            max_pixels_center = pixels_center[k];
    }

    // Keep everything if no component has pixels in the center
    if (max_pixels_center == 0) {
        res = 0;
        goto end;
    }

    size_t kept = 0;
    for (size_t k = 0; k < n; k++) {
        int is_border = (pixels_center[k] == 0) || (pixels_center[k] * 5 < comps[k].count);
        int is_noise = (comps[k].count * 20 < max_pixels_center);
        if (is_border || is_noise)
            can_be_removed[k] = 1;
        else
            kept++;
    }

    if (kept == 0) {
        res = 0;
        goto end;
    }

    for (int i = 0; i < total; i++) {
        if (m[i] >= 2 && can_be_removed[m[i] - 2])
            mask[i] = 0;
    }

    res = 0;

end:
    free(m);
    free(stack);
    free(comps);
    free(pixels_center);
    free(can_be_removed);
    return res;
}

static int label_pieces(unsigned char *mask, int w, int h, int *labels, int *stack) {
    int total = w * h;
    int nb = 0;
    for (int i = 0; i < total; i++) labels[i] = 0;

    for (int start = 0; start < total; start++) {
        if (!mask[start] || labels[start]) continue;

        nb++;
        int size_stack = 0;
        stack[size_stack++] = start;
        labels[start] = nb;
        while (size_stack > 0) {
            int i = stack[--size_stack];
            int x = i % w, y = i / w;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
                    int k = ny * w + nx;
                    if (mask[k] && !labels[k]) {
                        labels[k] = nb;
                        stack[size_stack++] = k;
                    }
                }
        }
    }
    return nb;
}

static int keep_pieces_of_median(unsigned char *raw, unsigned char *median, int w, int h) {
    int total = w * h;
    int nb_median = 0;
    for (int i = 0; i < total; i++) nb_median += median[i];
    if (nb_median == 0) return 0;

    int *labels = malloc(total * sizeof(int));
    int *stack = malloc(total * sizeof(int));
    if (!labels || !stack) {
        free(labels);
        free(stack);
        return 1;
    }

    int nb = label_pieces(raw, w, h, labels, stack);
    unsigned char *in_median = calloc(nb + 1, sizeof(unsigned char));
    if (!in_median) {
        free(labels);
        free(stack);
        return 1;
    }
    for (int i = 0; i < total; i++)
        if (median[i]) in_median[labels[i]] = 1;

    int nb_specks = 0;
    for (int l = 1; l <= nb; l++)
        if (!in_median[l]) nb_specks++;

    if (nb_specks > MAX_SPECKS) {
        memcpy(raw, median, total);
    } else {
        for (int i = 0; i < total; i++)
            if (raw[i] && !in_median[labels[i]]) raw[i] = 0;
    }

    free(labels);
    free(stack);
    free(in_median);
    return 0;
}

static int ink_on_line(const unsigned char *mask, int i, int len, int stride_i, int stride_j) {
    int count = 0;
    for (int j = 0; j < len; j++) count += mask[i * stride_i + j * stride_j];
    return count;
}

static void remove_line_on_side(unsigned char *mask, int n, int len, int stride_i, int stride_j,
                                int start, int dir) {
    int limit = n / 4;
    int k0 = -1;
    for (int k = 0; k < limit; k++) {
        int i = start + dir * k;
        if (ink_on_line(mask, i, len, stride_i, stride_j) * 10 >= len * LINE_RATIO) {
            k0 = k;
            break;
        }
    }
    if (k0 < 0) return;

    int k1 = k0;
    while (k1 + 1 < limit &&
           ink_on_line(mask, start + dir * (k1 + 1), len, stride_i, stride_j) * 10 >= len * LINE_RATIO)
        k1++;

    int gap = -1;
    for (int k = k1 + 1; k <= k1 + 1 + LINE_GAP_SEARCH && k < n / 2; k++) {
        if (ink_on_line(mask, start + dir * k, len, stride_i, stride_j) * 20 <= len) {
            gap = k;
            break;
        }
    }
    if (gap < 0) return;

    for (int k = k0; k < gap; k++) {
        int i = start + dir * k;
        for (int j = 0; j < len; j++) mask[i * stride_i + j * stride_j] = 0;
    }
}

static void remove_grid_lines(unsigned char *mask, int w, int h) {
    remove_line_on_side(mask, h, w, w, 1, 0, 1);
    remove_line_on_side(mask, h, w, w, 1, h - 1, -1);
    remove_line_on_side(mask, w, h, 1, w, 0, 1);
    remove_line_on_side(mask, w, h, 1, w, w - 1, -1);
}

/*
 * Otsu
 */
static int get_otsu_threshold(SDL_Surface *rgba) {
    double histo[256] = {0};
    for (int y = 0; y < rgba->h; y++) {
        const Uint8 *row = (const Uint8 *)rgba->pixels + (size_t)y * rgba->pitch;
        for (int x = 0; x < rgba->w; x++) histo[row[4 * x + 1]]++;
    }

    double tot = (double)rgba->w * rgba->h;
    double sum_all = 0.;
    for (int g = 0; g < 256; g++) sum_all += g * histo[g];

    double nb_dark = 0., sum_dark = 0., best = -1.;
    int res = 128;
    for (int t = 0; t < 256; t++) {
        nb_dark += histo[t];
        sum_dark += t * histo[t];
        double nb_light = tot - nb_dark;
        if (nb_dark == 0. || nb_light == 0.) continue;

        double mean_dark = sum_dark / nb_dark;
        double mean_light = (sum_all - sum_dark) / nb_light;
        double between = nb_dark * nb_light * (mean_dark - mean_light) * (mean_dark - mean_light);
        if (between > best) {
            best = between;
            res = t;
        }
    }
    return res;
}

static int remove_light_ink(SDL_Surface *ink, SDL_Surface *rgba) {
    int w = rgba->w, h = rgba->h;
    int t = get_otsu_threshold(rgba);

    unsigned char *dark = malloc((size_t)w * h);
    if (!dark)
        return 1;

    for (int y = 0; y < h; y++) {
        const Uint8 *src = (const Uint8 *)rgba->pixels + (size_t)y * rgba->pitch;
        const Uint8 *row = (const Uint8 *)ink->pixels + (size_t)y * ink->pitch;
        for (int x = 0; x < w; x++)
            dark[y * w + x] = row[4 * x] < 128 && src[4 * x + 1] <= t;
    }

    for (int y = 0; y < h; y++) {
        Uint8 *row = (Uint8 *)ink->pixels + (size_t)y * ink->pitch;
        for (int x = 0; x < w; x++) {
            if (row[4 * x] >= 128 || dark[y * w + x])
                continue;

            int near_dark = 0;
            for (int dy = -EDGE_DIST; dy <= EDGE_DIST && !near_dark; dy++)
                for (int dx = -EDGE_DIST; dx <= EDGE_DIST && !near_dark; dx++) {
                    int nx = x + dx, ny = y + dy;
                    if (nx >= 0 && ny >= 0 && nx < w && ny < h && dark[ny * w + nx]) near_dark = 1;
                }

            if (!near_dark) {
                row[4 * x] = 255;
                row[4 * x + 1] = 255;
                row[4 * x + 2] = 255;
            }
        }
    }

    free(dark);
    return 0;
}

static unsigned char *clean_mask(SDL_Surface *src) {
    if (!src)
        return NULL;

    SDL_Surface *rgba = SDL_ConvertSurfaceFormat(src, SDL_PIXELFORMAT_RGBA32, 0);
    if (!rgba)
        return NULL;

    int w = rgba->w, h = rgba->h, pad = MEDIAN_RADIUS;
    SDL_Surface *ink = create_ink_mask(rgba);
    if (ink) remove_light_ink(ink, rgba);
    SDL_FreeSurface(rgba);
    if (!ink)
        return NULL;

    SDL_Surface *padded = SDL_CreateRGBSurfaceWithFormat(
        0, w + 2 * pad, h + 2 * pad, 32, SDL_PIXELFORMAT_RGBA32);
    if (!padded) {
        SDL_FreeSurface(ink);
        return NULL;
    }
    SDL_FillRect(padded, NULL, SDL_MapRGBA(padded->format, 255, 255, 255, 255));
    SDL_Rect dst = {pad, pad, w, h};
    SDL_BlitSurface(ink, NULL, padded, &dst);
    SDL_FreeSurface(ink);

    unsigned char *mask = malloc((size_t)w * h);
    unsigned char *median = malloc((size_t)w * h);
    if (!mask || !median) {
        free(mask);
        free(median);
        SDL_FreeSurface(padded);
        return NULL;
    }

    for (int y = 0; y < h; y++) {
        const Uint8 *row = (const Uint8 *)padded->pixels + (size_t)(y + pad) * padded->pitch;
        for (int x = 0; x < w; x++)
            mask[y * w + x] = row[4 * (x + pad)] < 128;
    }

    median_filter(padded, MEDIAN_RADIUS, MEDIAN_RADIUS);
    for (int y = 0; y < h; y++) {
        const Uint8 *row = (const Uint8 *)padded->pixels + (size_t)(y + pad) * padded->pitch;
        for (int x = 0; x < w; x++)
            median[y * w + x] = row[4 * (x + pad)] < 128;
    }
    SDL_FreeSurface(padded);

    if (keep_pieces_of_median(mask, median, w, h) != 0) {
        free(mask);
        mask = NULL;
    }
    free(median);
    return mask;
}

int normalize_letter(SDL_Surface *lettre, double out[784]) {
    if (!lettre || !out)
        return 1;
    memset(out, 0, sizeof(double) * SIZE * SIZE);

    int w = lettre->w, h = lettre->h;
    unsigned char *mask = clean_mask(lettre);
    if (!mask)
        return 1;
    remove_grid_lines(mask, w, h);
    if (clean_bord(mask, w, h) != 0) {
        free(mask);
        return 1;
    }

    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (mask[y * w + x]) {
                if (x < x0) x0 = x;
                if (x > x1) x1 = x;
                if (y < y0) y0 = y;
                if (y > y1) y1 = y;
            }
    if (x1 < 0) {
        free(mask);
        return 1;
    }
    int bw = x1 - x0 + 1, bh = y1 - y0 + 1;

    double scale = (double)BOX / (bw > bh ? bw : bh);
    int nw = (int)lround(bw * scale), nh = (int)lround(bh * scale);
    if (nw < 1) nw = 1;
    if (nh < 1) nh = 1;

    // Re-scaling
    double small[BOX * BOX] = {0};
    for (int y = 0; y < nh; y++)
        for (int x = 0; x < nw; x++) {
            double sx0 = x0 + x / scale, sx1 = x0 + (x + 1) / scale;
            double sy0 = y0 + y / scale, sy1 = y0 + (y + 1) / scale;
            double acc = 0., area = 0.;
            for (int sy = (int)sy0; sy < (int)ceil(sy1) && sy <= y1; sy++)
                for (int sx = (int)sx0; sx < (int)ceil(sx1) && sx <= x1; sx++) {
                    double ox = fmin(sx + 1, sx1) - fmax(sx, sx0);
                    double oy = fmin(sy + 1, sy1) - fmax(sy, sy0);
                    if (ox <= 0 || oy <= 0)
                        continue;
                    acc += mask[sy * w + sx] * ox * oy;
                    area += ox * oy;
                }
            small[y * BOX + x] = area > 0 ? acc / area : 0.;
        }
    free(mask);

    double m = 0., cx = 0., cy = 0.;
    for (int y = 0; y < nh; y++)
        for (int x = 0; x < nw; x++) {
            double v = small[y * BOX + x];
            m += v;
            cx += v * x;
            cy += v * y;
        }
    int offx, offy;
    if (m > 0) {
        offx = (int)lround(SIZE / 2.0 - cx / m - 0.5);
        offy = (int)lround(SIZE / 2.0 - cy / m - 0.5);
    } else {
        offx = (SIZE - nw) / 2;
        offy = (SIZE - nh) / 2;
    }

    if (offx < 0) offx = 0;
    if (offy < 0) offy = 0;
    if (offx + nw > SIZE) offx = SIZE - nw;
    if (offy + nh > SIZE) offy = SIZE - nh;

    for (int y = 0; y < nh; y++)
        for (int x = 0; x < nw; x++)
            out[(y + offy) * SIZE + (x + offx)] = small[y * BOX + x];

    return 0;
}
