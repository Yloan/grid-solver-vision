#include "images.h"

#include <SDL2/SDL_image.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct LetterComponent {
  int x0;
  int y0;
  int x1;
  int y1;
  size_t area;
  double x;
  double y;
} LetterComponent;

typedef struct LetterRow {
  double x;
  double y;
  double spacing;
  double error;
  size_t columns;
  size_t support;
} LetterRow;

typedef struct LetterGrid {
  double x;
  double y;
  double dx;
  double dy;
  size_t columns;
  size_t rows;
  size_t support;
} LetterGrid;

typedef struct LinearFit {
  double n;
  double index;
  double position;
  double squared_index;
  double product;
} LinearFit;

static void fit_add(LinearFit *fit, double index, double position) {
  fit->n++;
  fit->index += index;
  fit->position += position;
  fit->squared_index += index * index;
  fit->product += index * position;
}

static void fit_line(const LinearFit *fit, double *origin, double *spacing) {
  double denominator = fit->n * fit->squared_index - fit->index * fit->index;
  if (denominator <= 0.0)
    return;
  *spacing = (fit->n * fit->product - fit->index * fit->position) / denominator;
  *origin = (fit->position - *spacing * fit->index) / fit->n;
}

static Solver_Status find_components(const SDL_Surface *surface,
                                     LetterComponent **result, size_t *count) {
  size_t width = (size_t)surface->w;
  size_t height = (size_t)surface->h;
  if (width == 0 || height == 0 || height > SIZE_MAX / width / sizeof(size_t))
    return STATUS_OOM;

  size_t pixels = width * height;
  uint8_t *ink = malloc(pixels);
  size_t *queue = malloc(pixels * sizeof *queue);
  size_t capacity = 128;
  LetterComponent *components = malloc(capacity * sizeof *components);
  if (ink == NULL || queue == NULL || components == NULL) {
    free(ink);
    free(queue);
    free(components);
    return STATUS_OOM;
  }

  uint8_t threshold = ink_threshold(surface);
  printf("gridless ink threshold: %u\n", (unsigned)threshold);
  for (size_t y = 0; y < height; y++) {
    const uint8_t *row = (const uint8_t *)surface->pixels + y * surface->pitch;
    for (size_t x = 0; x < width; x++)
      ink[y * width + x] = row[4 * x + 1] <= threshold;
  }

  *count = 0;
  for (size_t start = 0; start < pixels; start++) {
    if (!ink[start])
      continue;
    int x = (int)(start % width);
    int y = (int)(start / width);
    LetterComponent component = {.x0 = x, .x1 = x, .y0 = y, .y1 = y};
    size_t head = 0;
    size_t tail = 1;
    queue[0] = start;
    ink[start] = 0;
    while (head < tail) {
      size_t pixel = queue[head++];
      x = (int)(pixel % width);
      y = (int)(pixel / width);
      if (x < component.x0)
        component.x0 = x;
      if (x > component.x1)
        component.x1 = x;
      if (y < component.y0)
        component.y0 = y;
      if (y > component.y1)
        component.y1 = y;
      component.area++;

      for (int yy = y - 1; yy <= y + 1; yy++) {
        if (yy < 0 || yy >= surface->h)
          continue;
        for (int xx = x - 1; xx <= x + 1; xx++) {
          if (xx < 0 || xx >= surface->w)
            continue;
          size_t next = (size_t)yy * width + xx;
          if (ink[next]) {
            ink[next] = 0;
            queue[tail++] = next;
          }
        }
      }
    }

    int w = component.x1 - component.x0 + 1;
    int h = component.y1 - component.y0 + 1;
    if (h < 3 || h > surface->h / 8 || w > 2 * h || component.area < 4)
      continue;
    component.x = (component.x0 + component.x1) / 2.0;
    component.y = (component.y0 + component.y1) / 2.0;
    if (*count == capacity) {
      if (capacity > SIZE_MAX / 2 / sizeof *components) {
        free(ink);
        free(queue);
        free(components);
        return STATUS_OOM;
      }
      capacity *= 2;
      LetterComponent *grown =
          realloc(components, capacity * sizeof *components);
      if (grown == NULL) {
        free(ink);
        free(queue);
        free(components);
        return STATUS_OOM;
      }
      components = grown;
    }
    components[(*count)++] = component;
  }

  free(ink);
  free(queue);
  *result = components;
  return STATUS_OK;
}

static int compare_y(const void *left, const void *right) {
  const LetterComponent *a = left;
  const LetterComponent *b = right;
  return (a->y > b->y) - (a->y < b->y);
}

static int compare_x(const void *left, const void *right) {
  const LetterComponent *a = left;
  const LetterComponent *b = right;
  return (a->x > b->x) - (a->x < b->x);
}

static int letter_height(const LetterComponent *components, size_t count) {
  int best_height = 0;
  size_t best_count = 0;
  for (size_t i = 0; i < count; i++) {
    int height = components[i].y1 - components[i].y0 + 1;
    size_t matches = 0;
    for (size_t j = 0; j < count; j++) {
      int other = components[j].y1 - components[j].y0 + 1;
      if (abs(height - other) <= 1)
        matches++;
    }
    if (matches > best_count) {
      best_height = height;
      best_count = matches;
    }
  }
  return best_height;
}

static LetterRow fit_row(LetterComponent *letters, size_t count, int height) {
  LetterRow best = {0};
  qsort(letters, count, sizeof *letters, compare_x);
  for (size_t start = 0; start < count; start++) {
    for (size_t next = start + 1; next < count; next++) {
      double spacing = letters[next].x - letters[start].x;
      if (spacing < height * 0.9)
        continue;
      if (spacing > height * 4.0)
        break;
      double origin = letters[start].x;
      double y = letters[start].y + letters[next].y;
      double error = 0.0;
      size_t support = 2;
      long last = 1;
      LinearFit fit = {0};
      fit_add(&fit, 0.0, origin);
      fit_add(&fit, 1.0, letters[next].x);
      for (size_t j = next + 1; j < count; j++) {
        long index = lround((letters[j].x - origin) / spacing);
        if (index > last + 2)
          break;
        if (index <= last)
          continue;
        double distance = fabs(letters[j].x - origin - index * spacing);
        if (distance > spacing * 0.18)
          continue;
        last = index;
        support++;
        y += letters[j].y;
        error += distance * distance;
        fit_add(&fit, (double)index, letters[j].x);
        fit_line(&fit, &origin, &spacing);
      }

      size_t columns = (size_t)last + 1;
      if (support < 4 || (double)support / columns < 0.85)
        continue;
      error /= support;
      if (support > best.support ||
          (support == best.support && error < best.error)) {
        best = (LetterRow){.x = origin,
                           .y = y / support,
                           .spacing = spacing,
                           .error = error,
                           .columns = columns,
                           .support = support};
      }
    }
  }
  return best;
}

static size_t find_rows(LetterComponent *components, size_t count, int height,
                        LetterRow *rows) {
  size_t filtered = 0;
  for (size_t i = 0; i < count; i++) {
    int h = components[i].y1 - components[i].y0 + 1;
    int w = components[i].x1 - components[i].x0 + 1;
    if (h >= height * 0.65 && h <= height * 1.4 && w <= height * 2)
      components[filtered++] = components[i];
  }
  qsort(components, filtered, sizeof *components, compare_y);
  size_t row_count = 0;
  double tolerance = fmax(2.0, height * 0.3);
  for (size_t start = 0; start < filtered;) {
    size_t end = start + 1;
    while (end < filtered &&
           components[end].y - components[start].y <= tolerance)
      end++;
    LetterRow row = fit_row(components + start, end - start, height);
    if (row.support >= 4)
      rows[row_count++] = row;
    start = end;
  }
  return row_count;
}

static bool rows_match(const LetterRow *a, const LetterRow *b) {
  return a->columns == b->columns &&
         fabs(a->spacing - b->spacing) < a->spacing * 0.1 &&
         fabs(a->x - b->x) < a->spacing * 0.2;
}

static LetterGrid fit_grid(const LetterRow *rows, size_t count, int height) {
  LetterGrid best = {0};
  for (size_t start = 0; start < count; start++) {
    for (size_t next = start + 1; next < count; next++) {
      if (!rows_match(&rows[start], &rows[next]))
        continue;
      double spacing = rows[next].y - rows[start].y;
      if (spacing < height * 1.1 || spacing > height * 4.0)
        continue;
      double origin = rows[start].y;
      double x = rows[start].x + rows[next].x;
      double dx = rows[start].spacing + rows[next].spacing;
      size_t support = rows[start].support + rows[next].support;
      size_t matched = 2;
      long last = 1;
      LinearFit fit = {0};
      fit_add(&fit, 0.0, origin);
      fit_add(&fit, 1.0, rows[next].y);
      for (size_t j = next + 1; j < count; j++) {
        long index = lround((rows[j].y - origin) / spacing);
        if (index > last + 2)
          break;
        if (index <= last || !rows_match(&rows[start], &rows[j]))
          continue;
        double distance = fabs(rows[j].y - origin - index * spacing);
        if (distance > spacing * 0.18)
          continue;
        last = index;
        matched++;
        support += rows[j].support;
        x += rows[j].x;
        dx += rows[j].spacing;
        fit_add(&fit, (double)index, rows[j].y);
        fit_line(&fit, &origin, &spacing);
      }

      size_t row_count = (size_t)last + 1;
      size_t cells = row_count * rows[start].columns;
      if (matched < 4 || (double)support / cells < 0.85)
        continue;
      if (support > best.support) {
        best = (LetterGrid){.x = x / matched,
                            .y = origin,
                            .dx = dx / matched,
                            .dy = spacing,
                            .columns = rows[start].columns,
                            .rows = row_count,
                            .support = support};
      }
    }
  }
  return best;
}

static int cell_boundary(double center, double spacing, size_t index, int max) {
  long position = lround(center + ((double)index - 0.5) * spacing);
  if (position < 0)
    return 0;
  if (position > max)
    return max;
  return (int)position;
}

static Solver_Status export_grid(SDL_Surface *surface, char *letters_out,
                                 const LetterGrid *grid) {
  printf("horizontal spacing: %.2f\n", grid->dy);
  printf("vertical spacing: %.2f\n", grid->dx);
  printf("final grid: %zu columns x %zu rows\n", grid->columns, grid->rows);
  size_t exported = 0;
  for (size_t row = 0; row < grid->rows; row++) {
    int y0 = cell_boundary(grid->y, grid->dy, row, surface->h);
    int y1 = cell_boundary(grid->y, grid->dy, row + 1, surface->h);
    for (size_t col = 0; col < grid->columns; col++) {
      int x0 = cell_boundary(grid->x, grid->dx, col, surface->w);
      int x1 = cell_boundary(grid->x, grid->dx, col + 1, surface->w);
      SDL_Surface *cell = extract_cell(surface, x0, y0, x1 - x0, y1 - y0);
      if (cell == NULL)
        return STATUS_OOM;
      char path[1024];
      int length = snprintf(path, sizeof path, "%s/cell[%zu][%zu].png",
                            letters_out, row, col);
      bool saved = length >= 0 && (size_t)length < sizeof path &&
                   IMG_SavePNG(cell, path) == 0;
      SDL_FreeSurface(cell);
      if (!saved)
        return STATUS_IMAGE_SAVE_FAILED;
      printf("cell[%zu][%zu]: x=%d y=%d w=%d h=%d\n", row, col, x0, y0, x1 - x0,
             y1 - y0);
      exported++;
    }
  }
  printf("exported %zu letters\n", exported);
  return STATUS_OK;
}

Solver_Status export_gridless_letters(SDL_Surface *surface, char *letters_out, struct Box *g) {
  if (surface == NULL)
    return STATUS_ARG_SURFACE_MISSING;
  if (surface->format->format != SDL_PIXELFORMAT_RGBA32)
    return STATUS_INVALID_SURFACE_FORMAT;
  if (letters_out == NULL)
    return STATUS_IMAGE_SAVE_FAILED;

  printf("gridless image: %dx%d\n", surface->w, surface->h);
  LetterComponent *components = NULL;
  size_t count = 0;
  Solver_Status status = find_components(surface, &components, &count);
  if (status != STATUS_OK)
    return status;
  int height = letter_height(components, count);
  LetterRow *rows = calloc(count == 0 ? 1 : count, sizeof *rows);
  if (rows == NULL) {
    free(components);
    return STATUS_OOM;
  }
  size_t row_count = find_rows(components, count, height, rows);
  printf("letter components: %zu, regular rows: %zu\n", count, row_count);
  LetterGrid grid = fit_grid(rows, row_count, height);
  free(components);
  free(rows);
  if (grid.support == 0) {
    printf("no gridless lattice detected\n");
    return STATUS_GRID_NOT_FOUND;
  }
  printf("gridless lattice support: %zu/%zu\n", grid.support,
         grid.rows * grid.columns);

  if (g) {
    g->x = (int)lround(grid.x - grid.dx / 2);
    g->y = (int)lround(grid.y - grid.dy / 2);
    g->w = (int)lround(grid.columns * grid.dx);
    g->h = (int)lround(grid.rows * grid.dy);
  }
  return export_grid(surface, letters_out, &grid);
}
