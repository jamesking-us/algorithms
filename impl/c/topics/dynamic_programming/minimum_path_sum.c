// Minimum path sum: the cheapest way across a grid of costs, moving only right or down.
#include "algoviz/topic.h"

// The labels 0, 1, ..., count - 1.
static const char **numbers(int count) {
  const char **out = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) {
    out[k] = av_format("%d", k);
  }
  return out;
}

// Return the cells, as numbers, of a cheapest path from the top left corner to the bottom right one.
static AvInts minimum_path_sum(AvGrid *cost, AvTracer *t) {
  const int rows = av_grid_rows(cost);
  const int cols = av_grid_cols(cost);
  AvGrid *total = av_table(t, "total", numbers(rows), rows, numbers(cols), cols);
  // total[r][c]: the cost of the cheapest path from the top left corner to (r, c), both ends included

  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      int here = av_grid_get(cost, r, c);
      if (r == 0 && c == 0) {
        av_grid_set(total, r, c, here);
      } else if (r == 0) {
        int left = av_grid_get(total, r, c - 1);
        av_grid_set(total, r, c, left + here);  // the top row is reached only from the left
      } else if (c == 0) {
        int above = av_grid_get(total, r - 1, c);
        av_grid_set(total, r, c, above + here);  // the left column is reached only from above
      } else {
        int above = av_grid_get(total, r - 1, c);
        int left = av_grid_get(total, r, c - 1);
        av_grid_set(total, r, c, (above < left ? above : left) + here);
      }
    }
  }
  av_set(t, "cheapest", av_int(av_grid_value(total, rows - 1, cols - 1)));

  // Walk back from the bottom right corner, each time to the cheaper of the cells above and to the left.
  AvInts path = {0};
  int r = rows - 1;
  int c = cols - 1;
  while (true) {
    av_grid_mark(total, r, c, "path");
    av_grid_mark(cost, r, c, "path");
    av_push(&path, av_grid_cell(cost, r, c));
    if (r == 0 && c == 0) {
      break;
    }
    if (r == 0) {
      c--;
    } else if (c == 0) {
      r--;
    } else if (av_grid_value(total, r - 1, c) <= av_grid_value(total, r, c - 1)) {
      r--;
    } else {
      c--;
    }
  }
  for (int lo = 0, hi = path.len - 1; lo < hi; lo++, hi--) {
    int x = path.items[lo];
    path.items[lo] = path.items[hi];
    path.items[hi] = x;
  }
  return path;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *cost = av_grid(t, "cost", av_get(input, "cost"));
  minimum_path_sum(cost, t);
}

ALGOVIZ_TOPIC("dynamic-programming/minimum-path-sum", run);
