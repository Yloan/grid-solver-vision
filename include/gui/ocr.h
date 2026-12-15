#pragma once
#include <stddef.h>
#include <stdint.h>

#define OCR_MODEL_PATH "network.net"

#define UNKNOWN_LETTER '?'
#define WORD_NOT_FOUND SIZE_MAX

typedef struct Word {
    char * word;
    size_t x0, y0, x1, y1;
} Word;

typedef struct LetterGrid {
    char * letters;
    size_t rows;
    size_t cols;
} LetterGrid;

typedef struct WordList {
    Word * words;
    size_t count;
} WordList;

typedef struct OcrResult {
    LetterGrid grid;
    WordList words;
} OcrResult;

int recognize(const char * letters_dir, const char * words_dir, const char * model_path, OcrResult * result);
void solve_words(OcrResult * result);

void free_letter_grid(LetterGrid * grid);
void free_word_list(WordList * list);
void free_ocr_result(OcrResult * result);
