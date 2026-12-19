// Bead sort (gravity sort): each value is a row of beads on vertical rods; let the beads fall and read the rows.
#include "algoviz/topic.h"

static const char *const BEAD = "●";

// Sort a, whose values are non-negative and at most the number of rods (beads.cols()).
static void bead_sort(AvArray *a, AvGrid *beads, AvTracer *t) {
  int n = av_array_size(a);
  int rods = av_grid_cols(beads);
  // Thread the beads: row i holds a[i] beads, pushed against the left.
  av_note(t, "Thread a[i] beads onto row i, one on each of the first a[i] rods");
  bool *held = AV_NEW(bool, n * rods);  // held[r * rods + c]: a bead at row r on rod c?
  for (int i = 0; i < n; i++) {
    int value = av_array_get(a, i);
    for (int c = 0; c < value; c++) {
      av_grid_set_text(beads, i, c, BEAD);
      held[i * rods + c] = true;
    }
  }
  // Let the beads fall: on every rod they slide down and pile up at the bottom.
  av_note(t, "Let the beads fall: on each rod they slide down and pile up from the bottom row");
  for (int c = 0; c < rods; c++) {
    av_set(t, "rod", av_int(c + 1));
    int count = 0;
    for (int r = 0; r < n; r++) {
      if (held[r * rods + c]) {
        count++;
      }
    }
    av_set(t, "beads on the rod", av_int(count));
    for (int r = 0; r < n; r++) {
      bool below = r >= n - count;  // after the fall the bottom `count` rows of the rod hold a bead
      if (held[r * rods + c] && !below) {
        av_grid_clear(beads, r, c);
      } else if (below && !held[r * rods + c]) {
        av_grid_set_text(beads, r, c, BEAD);
      }
      held[r * rods + c] = below;
    }
  }
  av_set(t, "rod", av_null());
  av_set(t, "beads on the rod", av_null());
  // Read the rows from the top: each row now holds the next smallest value.
  av_note(t, "Read the rows from the top: count the beads in each");
  for (int r = 0; r < n; r++) {
    int count = 0;
    while (count < rods && held[r * rods + count]) {
      count++;
    }
    av_array_set(a, r, count);
    av_array_mark(a, r, "done");
  }
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *json = av_get(input, "values");
  int n = av_len(json);
  const int *values = av_as_ints(json);
  int rods = 0;
  for (int i = 0; i < n; i++) {
    if (i == 0 || values[i] > rods) {
      rods = values[i];
    }
  }
  AvArray *a = av_array(t, "a", values, n);
  const char **rows = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) {
    rows[i] = av_format("%d", i);
  }
  const char **cols = AV_NEW(const char *, rods);
  for (int c = 0; c < rods; c++) {
    cols[c] = av_format("%d", c + 1);
  }
  AvGrid *beads = av_table(t, "beads", rows, n, cols, rods);
  bead_sort(a, beads, t);
}

ALGOVIZ_TOPIC("sorting/bead-sort", run);
