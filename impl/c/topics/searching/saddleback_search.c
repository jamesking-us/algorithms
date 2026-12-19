// Saddleback search: find a value in a matrix whose rows and columns are sorted, from the top-right corner.
#include "algoviz/topic.h"

// Return whether target is in m, and set *row and *col to where it is, or -1 and -1 if it is absent.
// Every row of m rises from left to right and every column rises from top to bottom.
static bool saddleback_search(AvGrid *m, AvTracer *t, int target, int *row, int *col) {
  av_set(t, "target", av_int(target));
  *row = -1;
  *col = -1;
  int r = 0;
  int c = av_grid_cols(m) - 1;
  while (r < av_grid_rows(m) && c >= 0) {
    int value = av_grid_get(m, r, c);
    if (value == target) {
      av_grid_mark(m, r, c, "path");
      *row = r;
      *col = c;
      return true;
    }
    if (value > target) {
      // Everything below in this column is larger still: rule the column out.
      for (int below = r; below < av_grid_rows(m); below++) {
        av_grid_mark(m, below, c, "rejected");
      }
      c--;
    } else {
      // Everything to the left in this row is smaller still: rule the row out.
      for (int left = c; left >= 0; left--) {
        av_grid_mark(m, r, left, "rejected");
      }
      r++;
    }
  }
  av_note(t, "The search walked off the matrix: the target is not in it");
  return false;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *m = av_grid(t, "matrix", av_get(input, "matrix"));
  int row;
  int col;
  saddleback_search(m, t, (int)av_get_int(input, "target"), &row, &col);
}

ALGOVIZ_TOPIC("searching/saddleback-search", run);
