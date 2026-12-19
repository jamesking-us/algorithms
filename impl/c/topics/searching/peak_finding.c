// Peak finding: binary search on the slope finds a value no smaller than its neighbours, in a row of values
// or, column by column, in a grid.
#include "algoviz/topic.h"

// Return an index i with a[i] >= a[i - 1] and a[i] >= a[i + 1] (a missing neighbour counts as smaller).
static int find_peak(AvArray *a, AvTracer *t) {
  int lo = 0;
  int hi = av_array_size(a) - 1;
  av_array_range(a, "search", lo, hi);
  while (lo < hi) {
    int mid = lo + (hi - lo) / 2;
    av_array_pointer(a, "mid", mid);
    if (av_array_less(a, mid, mid + 1)) {
      // Uphill to the right: walking right from mid must reach a peak before the end.
      av_notef(t, "a[%d] < a[%d]: the slope rises, so a peak lies to the right", mid, mid + 1);
      for (int i = lo; i <= mid; ++i) {
        av_array_mark(a, i, "rejected");
      }
      lo = mid + 1;
    } else {
      // Level or downhill: walking left from mid + 1 must reach a peak at or after lo.
      av_notef(t, "a[%d] >= a[%d]: the slope falls, so a peak lies at %d or to its left", mid, mid + 1, mid);
      for (int i = mid + 1; i <= hi; ++i) {
        av_array_mark(a, i, "rejected");
      }
      hi = mid;
    }
    av_array_range(a, "search", lo, hi);
  }
  av_array_pointer(a, "mid", -1);
  av_array_mark(a, lo, "path");
  return lo;
}

// Return the row of a cell whose value is no smaller than the four cells around it, and set *column to its column.
static int find_peak_2d(AvGrid *m, AvTracer *t, int *column) {
  int lo = 0;
  int hi = av_grid_cols(m) - 1;
  while (true) {
    int mid = lo + (hi - lo) / 2;
    av_set(t, "column", av_int(mid));
    // The largest value in the middle column is no smaller than anything above or below it.
    int best = 0;
    int top = av_grid_get(m, 0, mid);
    for (int r = 1; r < av_grid_rows(m); ++r) {
      int value = av_grid_get(m, r, mid);
      if (value > top) {
        best = r;
        top = value;
      }
    }
    av_grid_mark(m, best, mid, "active");
    int left = mid > 0 ? av_grid_get(m, best, mid - 1) : top;
    if (left > top) {
      av_notef(t, "%d on the left beats the column's largest, %d: a peak lies in the columns to the left", left, top);
      for (int c = mid; c <= hi; ++c) {
        for (int r = 0; r < av_grid_rows(m); ++r) {
          av_grid_mark(m, r, c, "rejected");
        }
      }
      hi = mid - 1;
      continue;
    }
    int right = mid < av_grid_cols(m) - 1 ? av_grid_get(m, best, mid + 1) : top;
    if (right > top) {
      av_notef(t, "%d on the right beats the column's largest, %d: a peak lies in the columns to the right", right, top);
      for (int c = lo; c <= mid; ++c) {
        for (int r = 0; r < av_grid_rows(m); ++r) {
          av_grid_mark(m, r, c, "rejected");
        }
      }
      lo = mid + 1;
      continue;
    }
    av_notef(t, "%d is the largest in its column and no smaller than its left and right neighbours: a peak", top);
    av_grid_mark(m, best, mid, "path");
    *column = mid;
    return best;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  if (av_has(input, "values")) {
    AvArray *a = av_array_json(t, "a", av_get(input, "values"));
    find_peak(a, t);
  } else {
    AvGrid *m = av_grid(t, "heights", av_get(input, "heights"));
    int column;
    find_peak_2d(m, t, &column);
  }
}

ALGOVIZ_TOPIC("searching/peak-finding", run);
