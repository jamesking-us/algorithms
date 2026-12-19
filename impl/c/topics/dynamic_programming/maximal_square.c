// Maximal square: the largest square of 1s in a 0/1 matrix, from the squares that end one step up and left.
#include "algoviz/topic.h"

// The side of a largest all-1 square and the cell at its bottom-right corner.
typedef struct {
  int side;
  int row;
  int col;
} Square;

static int min3(int a, int b, int c) {
  int m = a < b ? a : b;
  return m < c ? m : c;
}

// Return (side, row, col): the side of a largest all-1 square and the cell at its bottom-right corner.
static Square maximal_square(AvGrid *matrix, AvTracer *t) {
  const int rows = av_grid_rows(matrix);
  const int cols = av_grid_cols(matrix);
  const char **row_labels = AV_NEW(const char *, rows);
  const char **col_labels = AV_NEW(const char *, cols);
  for (int r = 0; r < rows; r++) row_labels[r] = av_format("%d", r);
  for (int c = 0; c < cols; c++) col_labels[c] = av_format("%d", c);
  AvGrid *side = av_table(t, "side", row_labels, rows, col_labels, cols);
  int best = 0;
  int best_r = -1;
  int best_c = -1;
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      if (av_grid_get(matrix, r, c) == 0) {
        av_grid_set(side, r, c, 0);  // no square can end on a 0
        continue;
      }
      if (r == 0 || c == 0) {
        av_grid_set(side, r, c, 1);  // on the top or left edge only the 1 by 1 square fits
      } else {
        int up = av_grid_get(side, r - 1, c);
        int left = av_grid_get(side, r, c - 1);
        int diagonal = av_grid_get(side, r - 1, c - 1);
        // The square ending here is one bigger than the smallest of the three it overlaps.
        av_grid_set(side, r, c, 1 + min3(up, left, diagonal));
      }
      if (av_grid_value(side, r, c) > best) {
        best = av_grid_value(side, r, c);
        best_r = r;
        best_c = c;
        av_set(t, "largest side", av_int(best));
      }
    }
  }

  if (best == 0) {
    av_note(t, "The matrix holds no 1: there is no square");
    return (Square){0, -1, -1};
  }
  av_grid_mark(side, best_r, best_c, "done");
  for (int r = best_r - best + 1; r <= best_r; r++) {
    for (int c = best_c - best + 1; c <= best_c; c++) {
      av_grid_mark(matrix, r, c, "path");
    }
  }
  return (Square){best, best_r, best_c};
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *matrix = av_grid(t, "matrix", av_get(input, "matrix"));
  maximal_square(matrix, t);
}

ALGOVIZ_TOPIC("dynamic-programming/maximal-square", run);
