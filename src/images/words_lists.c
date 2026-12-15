#include "images.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>

#define TOLERANCE_TRESHOLD 4
#define MAX_X_RATIO_GAP 10
#define MAX_Y_RATIO_GAP 2
#define HEIGHT_TOLERANCE 35

static int axis_gap(int a, int a_len, int b, int b_len) {
    if (a + a_len <= b) return b - (a + a_len);
    if (b + b_len <= a) return a - (b + b_len);
    return 0;
}

/*
 * Compute the distance between 2 rectangle (ref point top left, both rect)
 */
static double distance(Box a, Box b) {
    double dx = axis_gap(a.x, a.w, b.x, b.w);
    double dy = axis_gap(a.y, a.h, b.y, b.h);
    return sqrt(dx * dx + dy * dy);
}

/*
 * We assume that word isn't NULL or size 0
 */
double get_nearest_box_distance(Boxes *words, size_t idx) {

    double min_dist = DBL_MAX;
    for (size_t i = 0; i < words->size; i++) {
        if ( i == idx) continue;
        double cur_dist = distance(words->boxes[idx], words->boxes[i]);
        if (min_dist > cur_dist) {
            min_dist = cur_dist;
        }
    }

    return min_dist;
}

int predicate(const void *a, const void *b) {
    double aa = *(double *) a;
    double bb = *(double *) b;

    return (aa > bb) - (aa < bb);
}

/*
 * return the median of the array
 */
double get_mediane(double *d, size_t size) {
    if (size % 2 == 1) return d[size / 2];
    return (d[size / 2] + d[(size / 2) - 1]) / 2;
}

/*
 * wo boxes are linked if :
 *  - they are closed
 *  - they have a similar text height and are close
 */
static int linked(Box a, Box b, double tolerance, double mediance_height) {
    if (distance(a, b) <= tolerance) return 1;

    double gap = fabs((double) (a.h - b.h)); // Gap between to heights' box
    if (gap > (HEIGHT_TOLERANCE * mediance_height) / 100) return 0; // doesn't have same size

    double dx = axis_gap(a.x, a.w, b.x, b.w), dy = axis_gap(a.y, a.h, b.y, b.h);

    int cy = abs((2 * a.y + a.h) - (2 * b.y + b.h));
    if (cy <= mediance_height) return 1;

    return dx <= MAX_X_RATIO_GAP * mediance_height && dy <= MAX_Y_RATIO_GAP * mediance_height;
}

static int aligned(Box a, Box b, double h) {
    return abs(a.x - b.x) * 2 <= h
        || abs((2 * a.x + a.w) - (2 * b.x + b.w)) <= h
        || abs((2 * a.y + a.h) - (2 * b.y + b.h)) <= h;
}

/*
 * Return 1 if an error occured, 0 otherwise
 * Fill keep by 1 if the word is in the words list, 0 if it doesn't belongs to it
 */

int get_words_list(Boxes *words, int **keep) {
    if (!keep || !words || words->size == 0) return 1;
    size_t size = words->size;

   if (size == 1) { (*keep)[0] = 1; return 0; }
    double *distances = calloc(size, sizeof(double));
    if (!distances) return 1;

    for (size_t i = 0; i < size; i++) {
        distances[i] = get_nearest_box_distance(words, i);
    }

    double *sort = calloc(size, sizeof(double));
    if (!sort) {
        free(distances);
        return 1;
    }
    for (size_t i = 0; i < size; i++) sort[i] = distances[i];

    qsort(sort, size, sizeof(double), predicate);
    double med = get_mediane(sort, size);
    double tolerance = TOLERANCE_TRESHOLD * med;
    if (tolerance < 1.) tolerance = 1.;

    for (size_t i = 0; i < size; i++) sort[i] = words->boxes[i].h;
    qsort(sort, size, sizeof(double), predicate);
    double mediane_height = get_mediane(sort, size);
    if (mediane_height < 1.) mediane_height = 1.;
    free(sort);

    int *groupes = calloc(size, sizeof(int));
    if (!groupes) { free(distances); return 1; }

    int cur_grp = 0;
    for (size_t i = 0; i < size; i++) {
        if (groupes[i] != 0) continue; // Already in a group
        cur_grp++;
        groupes[i] = cur_grp;

        int chang = 1;
        while (chang) {
            chang = 0;
            for (size_t j = 0; j < size; j++) {
                if (groupes[j] != 0) continue;
                for (size_t k = 0; k < size; k++) {
                    // j join the group if he is near of one its others members
                    if (
                        groupes[k] == cur_grp &&
                        linked(words->boxes[j], words->boxes[k], tolerance, mediane_height)
                        ) {
                        groupes[j] = cur_grp;
                        chang = 1;
                        break;
                    }
                }
            }
        }
    }

    int most_frequent_groupe = groupes[0];
    size_t count = 0;
    size_t max_count = 0;
    for (size_t i = 0; i < size; i++) {
        count = 0;
        for (size_t j = 0; j < size; j++) {
            if (groupes[i] == groupes[j]) count++;
        }

        if (count > max_count) {
            max_count = count;
            most_frequent_groupe = groupes[i];
        }
    }

    for (size_t i = 0; i < size; i++) {
        if (groupes[i] != most_frequent_groupe) {(*keep)[i] = 0; continue;}
        (*keep)[i] = max_count < 3;
        for (size_t j = 0; j < size && !(*keep)[i]; j++) {
            if (j != i && groupes[j] == most_frequent_groupe)
                (*keep)[i] = aligned(words->boxes[i], words->boxes[j], mediane_height);
        }
    }

    free(groupes);
    free(distances);
    return 0;
}
