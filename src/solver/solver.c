#include "solver.h"
#include <ctype.h>
#include <stdint.h>
#include <string.h>

uint64_t solver(char *word, char *grid, uint32_t w, uint32_t h) {
    uint32_t word_len = strlen(word);
    if (word_len == 0) return UINT64_MAX;
    for (int row = 0; row < (int)h; row ++) {
        for (int col = 0; col < (int)w; col++) {
            for (int dr = -1; dr < 2; dr++) {
                for (int dc = -1; dc < 2; dc++) {
                    if(dr == 0 && dc == 0) continue;
                    int end_row = row + dr * ((int)word_len - 1);
                    int end_col = col + dc * ((int)word_len - 1);
                    if (end_row < 0 || end_row >= (int)h || end_col < 0 \
                        || end_col >= (int)w) continue;
                    int i = 0;
                    for (; i < (int)word_len; i++) {
                        if (tolower(grid[(row + dr * i) * w + \
                            (col + dc * i)]) != tolower(word[i])) break;
                    }
                    if (i == (int)word_len) {
                        return encode_coords(row, col, end_row, end_col);
                    }
                }
            }
        }
    }
    return UINT64_MAX;
}
