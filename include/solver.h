#ifndef SOLVER_H
#define SOLVER_H

#include <stdint.h>
#include <stdbool.h>

#define encode_coords(row0, col0, row1, col1)                                  \
  ((uint64_t)(row0) << 48 | (uint64_t)(col0) << 32 | (uint32_t)(row1) << 16 |  \
   (col1))

#define decode_coords(data, row0, col0, row1, col1)                            \
  do {                                                                         \
    row0 = data >> 48;                                                         \
    col0 = (data >> 32) & 0xffff;                                              \
    row1 = (data >> 16) & 0xffff;                                              \
    col1 = (data) & 0xffff;                                                    \
  } while (0)

uint64_t solver(char *word, char *grid, uint32_t w, uint32_t h);

#endif /*SOLVER_H */
