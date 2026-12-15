#include "SDL_image.h"
#include "SDL_pixels.h"
#include "SDL_surface.h"
#include "errors.h"
#include "images.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINES 128

#define LINE_BAND_RADIUS 2
#define LINE_ALLOWED_GAP 8
#define LINE_NMS_RADIUS 6
#define LINE_PLATEAU_RADIUS 8
#define LINE_MIN_STRENGTH_PERCENT 5
#define LINE_RELATIVE_STRENGTH_PERCENT 12
#define GRID_INTERSECTION_RADIUS 3
#define GRID_MIN_INTERSECTION_RATIO 0.25
//
// typedef struct Box {
//   uint32_t x;
//   uint32_t y;
//   uint32_t w;
//   uint32_t h;
// } Box;

typedef struct Lines {
  uint32_t pos[MAX_LINES];
  size_t count;
} Lines;

Box get_cell_from_lines(const Lines *hline, const Lines *vline, int col,
                        int row) {
  uint32_t y0 = hline->pos[row];
  uint32_t y1 = hline->pos[row + 1];

  uint32_t x0 = vline->pos[col];
  uint32_t x1 = vline->pos[col + 1];

  return (Box){
      .x = x0,
      .y = y0,
      .w = x1 - x0,
      .h = y1 - y0,
  };
}

SDL_Surface *extract_cell(SDL_Surface *source, int x, int y, int w, int h) {
  if (source == NULL || w <= 0 || h <= 0)
    return NULL;

  SDL_Surface *cell =
      SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGBA32);

  if (cell == NULL)
    return NULL;

  SDL_Rect src_rect = {x, y, w, h};

  SDL_Rect dst_rect = {0, 0, w, h};

  if (SDL_BlitSurface(source, &src_rect, cell, &dst_rect) < 0) {
    SDL_FreeSurface(cell);
    return NULL;
  }

  return cell;
}

static int comparator(const void *a, const void *b) {
  uint32_t av = *(const uint32_t *)a;

  uint32_t bv = *(const uint32_t *)b;

  return (av > bv) - (av < bv);
}

static uint32_t horizontal_line_strength(const SDL_Surface *surface, int32_t y);
static uint32_t vertical_line_strength(const SDL_Surface *surface, int32_t x);

static void merge_lines(Lines *lines, const SDL_Surface *surface,
                        bool horizontal) {
  if (lines == NULL || lines->count < 2) {
    return;
  }

  qsort(lines->pos, lines->count, sizeof(uint32_t), comparator);

  size_t write = 0;
  size_t i = 0;

  while (i < lines->count) {

    uint32_t group_start = lines->pos[i];

    uint32_t best_position = group_start;
    uint32_t best_strength =
        horizontal ? horizontal_line_strength(surface, (int32_t)group_start)
                   : vertical_line_strength(surface, (int32_t)group_start);
    size_t j = i + 1;

    while (j < lines->count && lines->pos[j] - group_start <= 10) {
      uint32_t position = lines->pos[j];
      uint32_t strength =
          horizontal ? horizontal_line_strength(surface, (int32_t)position)
                     : vertical_line_strength(surface, (int32_t)position);
      if (strength > best_strength) {
        best_position = position;
        best_strength = strength;
      }
      j++;
    }

    lines->pos[write++] = best_position;

    i = j;
  }

  lines->count = write;
}

static bool pixel_is_ink(const SDL_Surface *surface, int32_t x, int32_t y) {
  const uint8_t *pixel =
      (const uint8_t *)surface->pixels + surface->pitch * y + 4 * x;

  return pixel[1] < INK_THRESHOLD;
}

static uint32_t horizontal_line_strength(const SDL_Surface *surface,
                                         int32_t y) {
  int32_t start = -1;
  int32_t last_ink = -1;
  uint32_t gap = 0;
  uint32_t best = 0;

  for (int32_t x = 0; x < surface->w; x++) {
    bool has_ink = false;

    int32_t y0 = y - LINE_BAND_RADIUS;

    int32_t y1 = y + LINE_BAND_RADIUS;

    if (y0 < 0)
      y0 = 0;

    if (y1 >= surface->h)
      y1 = surface->h - 1;

    for (int32_t yy = y0; yy <= y1; yy++) {
      if (pixel_is_ink(surface, x, yy)) {
        has_ink = true;
        break;
      }
    }

    if (has_ink) {

      if (start < 0)
        start = x;

      last_ink = x;
      gap = 0;

      uint32_t span = (uint32_t)(last_ink - start + 1);

      if (span > best)
        best = span;
    } else if (start >= 0) {

      gap++;

      if (gap > LINE_ALLOWED_GAP) {
        start = -1;
        last_ink = -1;
        gap = 0;
      }
    }
  }

  return best;
}

static uint32_t vertical_line_strength(const SDL_Surface *surface, int32_t x) {
  int32_t start = -1;
  int32_t last_ink = -1;
  uint32_t gap = 0;
  uint32_t best = 0;

  for (int32_t y = 0; y < surface->h; y++) {
    bool has_ink = false;

    int32_t x0 = x - LINE_BAND_RADIUS;

    int32_t x1 = x + LINE_BAND_RADIUS;

    if (x0 < 0)
      x0 = 0;

    if (x1 >= surface->w)
      x1 = surface->w - 1;

    for (int32_t xx = x0; xx <= x1; xx++) {
      if (pixel_is_ink(surface, xx, y)) {
        has_ink = true;
        break;
      }
    }

    if (has_ink) {

      if (start < 0)
        start = y;

      last_ink = y;
      gap = 0;

      uint32_t span = (uint32_t)(last_ink - start + 1);

      if (span > best)
        best = span;
    } else if (start >= 0) {

      gap++;

      if (gap > LINE_ALLOWED_GAP) {
        start = -1;
        last_ink = -1;
        gap = 0;
      }
    }
  }

  return best;
}

static bool select_line_candidates(const uint32_t *strength, size_t count,
                                   uint32_t scan_length, const char *axis_name,
                                   Lines *out) {
  if (strength == NULL || out == NULL || count == 0) {
    return false;
  }

  out->count = 0;

  uint32_t *work = malloc(count * sizeof *work);

  if (work == NULL)
    return false;

  memcpy(work, strength, count * sizeof *work);

  uint32_t max_strength = 0;

  for (size_t i = 0; i < count; i++) {
    if (work[i] > max_strength) {
      max_strength = work[i];
    }
  }

  uint32_t absolute_min =
      (uint32_t)(((uint64_t)scan_length * LINE_MIN_STRENGTH_PERCENT) / 100);

  if (absolute_min < 12)
    absolute_min = 12;

  uint32_t relative_min =
      (uint32_t)(((uint64_t)max_strength * LINE_RELATIVE_STRENGTH_PERCENT) /
                 100);

  uint32_t min_strength =
      absolute_min > relative_min ? absolute_min : relative_min;

  printf("%s line strength: "
         "max=%u min=%u\n",
         axis_name, max_strength, min_strength);

  while (out->count < MAX_LINES) {
    uint32_t best_strength = 0;
    size_t best_index = 0;

    for (size_t i = 0; i < count; i++) {
      if (work[i] > best_strength) {
        best_strength = work[i];

        best_index = i;
      }
    }

    if (best_strength < min_strength) {
      break;
    }

    uint32_t plateau_min = (uint32_t)(((uint64_t)best_strength * 90) / 100);

    size_t left = best_index;

    size_t right = best_index;

    while (left > 0 && best_index - left < LINE_PLATEAU_RADIUS &&
           work[left - 1] >= plateau_min) {
      left--;
    }

    while (right + 1 < count && right - best_index < LINE_PLATEAU_RADIUS &&
           work[right + 1] >= plateau_min) {
      right++;
    }

    uint32_t position = (uint32_t)(left + (right - left) / 2);

    out->pos[out->count++] = position;

    printf("detected %s candidate "
           "at %u strength=%u\n",
           axis_name, position, best_strength);

    size_t suppress_start =
        position > LINE_NMS_RADIUS ? position - LINE_NMS_RADIUS : 0;

    size_t suppress_end = position + LINE_NMS_RADIUS;

    if (suppress_end >= count) {
      suppress_end = count - 1;
    }

    for (size_t i = suppress_start; i <= suppress_end; i++) {
      work[i] = 0;
    }
  }

  free(work);

  qsort(out->pos, out->count, sizeof(uint32_t), comparator);

  return true;
}

static bool detect_oriented_line_candidates(const SDL_Surface *surface,
                                            Lines *hline, Lines *vline) {
  if (surface == NULL || hline == NULL || vline == NULL) {
    return false;
  }

  uint32_t *row_strength = calloc((size_t)surface->h, sizeof *row_strength);

  uint32_t *col_strength = calloc((size_t)surface->w, sizeof *col_strength);

  if (row_strength == NULL || col_strength == NULL) {
    free(row_strength);
    free(col_strength);
    return false;
  }

  for (int32_t y = 0; y < surface->h; y++) {
    row_strength[y] = horizontal_line_strength(surface, y);
  }

  for (int32_t x = 0; x < surface->w; x++) {
    col_strength[x] = vertical_line_strength(surface, x);
  }

  bool horizontal_ok =
      select_line_candidates(row_strength, (size_t)surface->h,
                             (uint32_t)surface->w, "horizontal", hline);

  bool vertical_ok =
      select_line_candidates(col_strength, (size_t)surface->w,
                             (uint32_t)surface->h, "vertical", vline);

  free(row_strength);
  free(col_strength);

  return horizontal_ok && vertical_ok;
}

static bool find_nearest_line(const Lines *lines, uint32_t predicted,
                              uint32_t tolerance, uint32_t *result) {
  if (lines == NULL || result == NULL) {
    return false;
  }

  uint32_t best_diff = tolerance + 1;

  for (size_t i = 0; i < lines->count; i++) {
    uint32_t diff = lines->pos[i] > predicted ? lines->pos[i] - predicted
                                              : predicted - lines->pos[i];

    if (diff < best_diff) {
      best_diff = diff;
      *result = lines->pos[i];
    }
  }

  return best_diff <= tolerance;
}

static bool find_best_anchor(const Lines *lines, uint32_t spacing,
                             uint32_t tolerance, uint32_t *anchor_out) {
  if (lines == NULL || lines->count == 0 || spacing == 0 ||
      anchor_out == NULL) {
    return false;
  }

  size_t best_length = 0;
  uint32_t best_anchor = 0;

  for (size_t start_index = 0; start_index < lines->count; start_index++) {
    uint32_t chain[MAX_LINES];

    size_t chain_count = 1;

    chain[0] = lines->pos[start_index];

    size_t search_from = start_index + 1;

    uint32_t expected = lines->pos[start_index];

    while (chain_count < MAX_LINES && expected <= UINT32_MAX - spacing) {
      expected += spacing;

      bool found = false;

      size_t best_index = 0;
      uint32_t best_diff = tolerance + 1;

      for (size_t i = search_from; i < lines->count; i++) {
        if (lines->pos[i] > expected + tolerance) {
          break;
        }

        uint32_t diff = lines->pos[i] > expected ? lines->pos[i] - expected
                                                 : expected - lines->pos[i];

        if (diff < best_diff) {
          best_diff = diff;
          best_index = i;
          found = true;
        }
      }

      if (!found)
        break;

      chain[chain_count++] = lines->pos[best_index];

      search_from = best_index + 1;
    }

    if (chain_count > best_length) {
      best_length = chain_count;

      best_anchor = chain[chain_count / 2];
    }
  }

  if (best_length < 2)
    return false;

  *anchor_out = best_anchor;

  return true;
}

typedef struct LatticePoint {
  uint32_t predicted;
  uint32_t snapped;
  uint32_t strength;
  bool supported;
} LatticePoint;

static int score_lattice_interval(const LatticePoint *points, size_t start,
                                  size_t end, size_t *support_count_out) {
  if (points == NULL || start > end) {
    return 0;
  }

  const int support_reward = 5;

  int score = 0;

  size_t supports = 0;
  size_t missing_run = 0;

  for (size_t i = start; i <= end; i++) {
    if (points[i].supported) {

      supports++;
      missing_run = 0;

      score += support_reward;
    } else {

      missing_run++;

      int penalty = 2 + (int)(2 * (missing_run - 1));

      score -= penalty;
    }
  }

  if (support_count_out != NULL)
    *support_count_out = supports;

  return score;
}

static bool rebuild_best_lattice_interval(Lines *lines, uint32_t spacing,
                                          uint32_t phase_origin,
                                          uint32_t anchor,
                                          const SDL_Surface *surface,
                                          bool horizontal) {
  if (lines == NULL || lines->count == 0 || spacing == 0) {
    return false;
  }

  uint32_t snap_tolerance = 8;

  if (spacing <= snap_tolerance * 2) {
    snap_tolerance = (spacing - 1) / 2;
  }

  uint32_t min_pos = lines->pos[0];

  uint32_t max_pos = lines->pos[lines->count - 1];

  int64_t lower_bound = (int64_t)min_pos - (int64_t)(spacing / 2);

  if (lower_bound < 0)
    lower_bound = 0;

  int64_t upper_bound = (int64_t)max_pos + (int64_t)(spacing / 2);

  if (upper_bound > (int64_t)UINT32_MAX) {
    upper_bound = (int64_t)UINT32_MAX;
  }

  int64_t first = (int64_t)phase_origin;

  while (first - (int64_t)spacing >= lower_bound) {
    first -= (int64_t)spacing;
  }

  while (first < lower_bound) {
    first += (int64_t)spacing;
  }

  LatticePoint points[MAX_LINES];

  size_t point_count = 0;
  uint32_t strongest = 0;

  int64_t predicted = first;

  while (predicted <= upper_bound && point_count < MAX_LINES) {
    uint32_t position = (uint32_t)predicted;

    uint32_t snapped = 0;

    bool supported =
        find_nearest_line(lines, position, snap_tolerance, &snapped);

    points[point_count].predicted = position;

    points[point_count].snapped = supported ? snapped : position;

    points[point_count].supported = supported;

    int32_t sample = (int32_t)points[point_count].snapped;
    uint32_t strength = horizontal ? horizontal_line_strength(surface, sample)
                                   : vertical_line_strength(surface, sample);
    points[point_count].strength = strength;
    if (supported && strength > strongest)
      strongest = strength;

    point_count++;

    if (predicted > (int64_t)UINT32_MAX - (int64_t)spacing) {
      break;
    }

    predicted += (int64_t)spacing;
  }

  if (point_count < 2)
    return false;

  size_t anchor_index = 0;

  uint32_t anchor_diff = UINT32_MAX;

  for (size_t i = 0; i < point_count; i++) {
    uint32_t diff = points[i].predicted > anchor ? points[i].predicted - anchor
                                                 : anchor - points[i].predicted;

    if (diff < anchor_diff) {
      anchor_diff = diff;
      anchor_index = i;
    }
  }

  const size_t min_supports = 4;

  const double min_occupancy = 0.60;

  bool found_interval = false;

  size_t best_start = 0;
  size_t best_end = 0;

  size_t best_supports = 0;

  int best_score = 0;

  double best_occupancy = 0.0;

  for (size_t start = 0; start <= anchor_index; start++) {
    if (!points[start].supported || points[start].strength < strongest / 2)
      continue;

    for (size_t end = anchor_index; end < point_count; end++) {
      if (!points[end].supported || points[end].strength < strongest / 2)
        continue;

      size_t supports = 0;

      int score = score_lattice_interval(points, start, end, &supports);

      size_t length = end - start + 1;

      double occupancy = (double)supports / (double)length;

      if (supports < min_supports || occupancy < min_occupancy) {
        continue;
      }

      if (!found_interval ||

          score > best_score ||

          (score == best_score && supports > best_supports) ||

          (score == best_score && supports == best_supports &&
           occupancy > best_occupancy)) {
        found_interval = true;

        best_start = start;
        best_end = end;

        best_supports = supports;

        best_score = score;

        best_occupancy = occupancy;
      }
    }
  }

  if (!found_interval)
    return false;

  bool can_extend_left = best_start > 0 && !points[best_start - 1].supported;

  bool can_extend_right =
      best_end + 1 < point_count && !points[best_end + 1].supported;

  if (can_extend_left) {
    can_extend_left = points[best_start - 1].strength >= strongest / 2;
  }

  if (can_extend_right) {
    can_extend_right = points[best_end + 1].strength >= strongest / 2;
  }

  size_t extended_start = best_start;

  size_t extended_end = best_end;

  size_t best_extra = 0;

  for (size_t add_left = 0; add_left <= 1; add_left++) {
    if (add_left && !can_extend_left) {
      continue;
    }

    for (size_t add_right = 0; add_right <= 1; add_right++) {
      if (add_right && !can_extend_right) {
        continue;
      }

      size_t candidate_start = best_start - add_left;

      size_t candidate_end = best_end + add_right;

      size_t candidate_length = candidate_end - candidate_start + 1;

      double occupancy = (double)best_supports / (double)candidate_length;

      if (occupancy < min_occupancy) {
        continue;
      }

      size_t extra = add_left + add_right;

      if (extra > best_extra) {
        best_extra = extra;

        extended_start = candidate_start;

        extended_end = candidate_end;
      }
    }
  }

  Lines rebuilt = {0};

  for (size_t i = extended_start;
       i <= extended_end && rebuilt.count < MAX_LINES; i++) {
    uint32_t position =
        points[i].supported ? points[i].snapped : points[i].predicted;

    if (rebuilt.count > 0 && position <= rebuilt.pos[rebuilt.count - 1]) {
      position = points[i].predicted;
    }

    if (rebuilt.count > 0 && position <= rebuilt.pos[rebuilt.count - 1]) {
      return false;
    }

    rebuilt.pos[rebuilt.count++] = position;
  }

  if (rebuilt.count < 2)
    return false;

  *lines = rebuilt;

  return true;
}

static bool find_best_regular_sequence(Lines *lines, uint32_t *spacing_out,
                                       const SDL_Surface *surface,
                                       bool horizontal) {
  if (lines == NULL || surface == NULL || lines->count < 4) {
    return false;
  }

  qsort(lines->pos, lines->count, sizeof(uint32_t), comparator);

  const uint32_t tolerance = 5;

  uint32_t strengths[MAX_LINES];

  for (size_t i = 0; i < lines->count; i++) {
    strengths[i] =
        horizontal ? horizontal_line_strength(surface, (int32_t)lines->pos[i])
                   : vertical_line_strength(surface, (int32_t)lines->pos[i]);
  }

  const double min_occupancy = 0.60;

  const size_t min_matches = 4;

  uint32_t min_pos = lines->pos[0];

  uint32_t max_pos = lines->pos[lines->count - 1];

  uint32_t lower_bound = min_pos > tolerance ? min_pos - tolerance : 0;

  uint32_t upper_bound =
      max_pos <= UINT32_MAX - tolerance ? max_pos + tolerance : UINT32_MAX;

  uint32_t best_spacing = 0;
  uint32_t best_origin = 0;

  size_t best_matches = 0;

  double best_occupancy = 0.0;
  double best_score = 0.0;

  uint32_t max_spacing = max_pos - min_pos;
  bool *spacing_candidates =
      calloc((size_t)max_spacing + 1, sizeof *spacing_candidates);

  if (spacing_candidates == NULL)
    return false;

  for (size_t i = 0; i < lines->count; i++) {
    for (size_t j = i + 1; j < lines->count; j++) {
      uint32_t difference = lines->pos[j] - lines->pos[i];

      for (uint32_t divisor = 1; divisor <= 4; divisor++) {
        uint32_t spacing =
            (uint32_t)(((uint64_t)difference + divisor / 2) / divisor);

        if (spacing >= 10)
          spacing_candidates[spacing] = true;
      }
    }
  }

  for (uint32_t spacing = 10; spacing <= max_spacing; spacing++) {
    if (!spacing_candidates[spacing])
      continue;

    for (size_t o = 0; o < lines->count; o++) {
      uint32_t origin = lines->pos[o];

      uint32_t start = origin;

      while (start >= lower_bound + spacing) {
        start -= spacing;
      }

      size_t predicted_count = 0;
      size_t matches = 0;
      uint64_t evidence = 0;

      uint32_t expected = start;

      while (expected <= upper_bound) {
        predicted_count++;

        uint32_t nearest = 0;

        if (find_nearest_line(lines, expected, tolerance, &nearest)) {
          matches++;

          for (size_t i = 0; i < lines->count; i++) {
            if (lines->pos[i] == nearest) {
              evidence += strengths[i];
              break;
            }
          }
        }

        if (expected > UINT32_MAX - spacing) {
          break;
        }

        expected += spacing;
      }

      if (predicted_count == 0)
        continue;

      double occupancy = (double)matches / (double)predicted_count;

      if (matches < min_matches || occupancy < min_occupancy) {
        continue;
      }

      double mean_strength = (double)evidence / predicted_count;
      double score = (double)evidence * mean_strength;

      if (score > best_score ||
          (score == best_score &&
           (matches > best_matches ||
            (matches == best_matches && occupancy > best_occupancy) ||
            (matches == best_matches && occupancy == best_occupancy &&
             (best_spacing == 0 || spacing < best_spacing))))) {
        best_score = score;
        best_matches = matches;

        best_occupancy = occupancy;

        best_spacing = spacing;

        best_origin = origin;
      }
    }
  }

  free(spacing_candidates);

  if (best_spacing == 0)
    return false;

  uint32_t best_anchor = 0;

  if (!find_best_anchor(lines, best_spacing, 8, &best_anchor)) {
    return false;
  }

  if (!rebuild_best_lattice_interval(lines, best_spacing, best_origin,
                                     best_anchor, surface, horizontal)) {
    return false;
  }

  if (spacing_out != NULL)
    *spacing_out = best_spacing;

  return true;
}

static bool neighborhood_has_ink(const SDL_Surface *surface, uint32_t x,
                                 uint32_t y, uint32_t radius) {
  int32_t x0 = (int32_t)x - (int32_t)radius;

  int32_t x1 = (int32_t)x + (int32_t)radius;

  int32_t y0 = (int32_t)y - (int32_t)radius;

  int32_t y1 = (int32_t)y + (int32_t)radius;

  if (x0 < 0)
    x0 = 0;

  if (y0 < 0)
    y0 = 0;

  if (x1 >= surface->w)
    x1 = surface->w - 1;

  if (y1 >= surface->h)
    y1 = surface->h - 1;

  for (int32_t yy = y0; yy <= y1; yy++) {
    for (int32_t xx = x0; xx <= x1; xx++) {
      if (pixel_is_ink(surface, xx, yy)) {
        return true;
      }
    }
  }

  return false;
}

static bool validate_visible_grid(const SDL_Surface *surface,
                                  const Lines *hline, const Lines *vline,
                                  double *confidence_out) {
  if (surface == NULL || hline == NULL || vline == NULL || hline->count < 4 ||
      vline->count < 4) {
    if (confidence_out != NULL)
      *confidence_out = 0.0;

    return false;
  }

  size_t supported = 0;
  size_t total = 0;

  for (size_t row = 0; row < hline->count; row++) {
    for (size_t col = 0; col < vline->count; col++) {
      total++;

      if (neighborhood_has_ink(surface, vline->pos[col], hline->pos[row],
                               GRID_INTERSECTION_RADIUS)) {
        supported++;
      }
    }
  }

  if (total == 0) {
    if (confidence_out != NULL)
      *confidence_out = 0.0;

    return false;
  }

  double confidence = (double)supported / (double)total;

  if (confidence_out != NULL)
    *confidence_out = confidence;

  return confidence >= GRID_MIN_INTERSECTION_RATIO;
}

static Solver_Status export_grid_letters(SDL_Surface *surface,
                                         char *letters_out,
                                         const SDL_Surface *mask,
                                         struct Box *g) {
  if (surface == NULL)
    return STATUS_ARG_SURFACE_MISSING;

  if (surface->format->format != SDL_PIXELFORMAT_RGBA32) {
    return STATUS_INVALID_SURFACE_FORMAT;
  }

  printf("image: %dx%d\n", surface->w, surface->h);

  Lines vline = {0};
  Lines hline = {0};

  if (!detect_oriented_line_candidates(mask, &hline, &vline)) {
    return STATUS_OOM;
  }

  printf("vertical_lines=%zu "
         "horizontal_lines=%zu\n",
         vline.count, hline.count);

  merge_lines(&vline, mask, false);
  merge_lines(&hline, mask, true);

  printf("merged:\n");

  printf("vertical_lines=%zu "
         "horizontal_lines=%zu\n",
         vline.count, hline.count);

  uint32_t vmed = 0;
  uint32_t hmed = 0;

  if (!find_best_regular_sequence(&vline, &vmed, mask, false)) {
    printf("no regular vertical "
           "sequence found\n");

    return STATUS_GRID_NOT_FOUND;
  }

  if (!find_best_regular_sequence(&hline, &hmed, mask, true)) {
    printf("no regular horizontal "
           "sequence found\n");

    return STATUS_GRID_NOT_FOUND;
  }

  printf("vertical spacing: %u\n", vmed);

  printf("horizontal spacing: %u\n", hmed);

  double grid_confidence = 0.0;

  if (!validate_visible_grid(mask, &hline, &vline, &grid_confidence)) {
    printf("visible grid confidence: %.1f%%\n"
           "no visible grid detected\n",
           grid_confidence * 100.0);

    return STATUS_GRID_NOT_FOUND;
  }

  printf("visible grid confidence: %.1f%%\n", grid_confidence * 100.0);

  printf("final grid: "
         "%zu columns x %zu rows\n",

         vline.count > 0 ? vline.count - 1 : 0,

         hline.count > 0 ? hline.count - 1 : 0);

  char name[1024];

  size_t exported = 0;

  for (size_t row = 0; row + 1 < hline.count; row++) {
    for (size_t col = 0; col + 1 < vline.count; col++) {
      Box rect = get_cell_from_lines(&hline, &vline, (int)col, (int)row);

      printf("cell[%zu][%zu]: "
             "x=%u y=%u "
             "w=%u h=%u\n",

             row, col,

             rect.x, rect.y, rect.w, rect.h);

      SDL_Surface *cell = extract_cell(surface, (int)rect.x, (int)rect.y,
                                       (int)rect.w, (int)rect.h);

      snprintf(name, sizeof(name),

               "%s/cell[%zu][%zu].png",

               letters_out, row, col);

      if (cell != NULL) {

        if (IMG_SavePNG(cell, name) < 0) {
          fprintf(stderr, "failed to save: %s\n", IMG_GetError());
        }

        SDL_FreeSurface(cell);

        exported++;
      }
    }
  }

  printf("exported %zu letters\n", exported);
  if (g) {
    g->x = (int)vline.pos[0];
    g->y = (int)hline.pos[0];
    g->w = (int)(vline.pos[vline.count - 1] - vline.pos[0]);
    g->h = (int)(hline.pos[hline.count - 1] - hline.pos[0]);
  }
  return STATUS_OK;
}

Solver_Status export_letters(SDL_Surface *surface, char *letters_out,
                             struct Box *g) {
  if (surface == NULL)
    return STATUS_ARG_SURFACE_MISSING;
  if (surface->format->format != SDL_PIXELFORMAT_RGBA32)
    return STATUS_INVALID_SURFACE_FORMAT;

  SDL_Surface *mask = create_ink_mask(surface);
  if (mask == NULL)
    return STATUS_OOM;

  Solver_Status status = export_grid_letters(surface, letters_out, mask, g);
  SDL_FreeSurface(mask);
  return status;
}
