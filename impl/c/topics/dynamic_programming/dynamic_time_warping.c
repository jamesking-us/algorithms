// Dynamic time warping: how alike two series are when either may run faster or slower in places.
#include <stdlib.h>

#include "algoviz/topic.h"

// A matched pair: sample i of a with sample j of b.
typedef struct {
  int i;
  int j;
} Pair;

typedef AV_VEC(Pair) Pairs;

static int max_of(const int *v, int n) {
  int m = v[0];
  for (int k = 1; k < n; k++) {
    if (v[k] > m) m = v[k];
  }
  return m;
}

static int min3(int a, int b, int c) {
  int m = a < b ? a : b;
  return m < c ? m : c;
}

// Match every sample of a with one or more samples of b, and the other way round, keeping both
// in order, so that the total of |a[i] - b[j]| over the matched pairs is as small as possible.
// Return the matched pairs (i, j) from first to last. Both series have at least one sample.
static Pairs dynamic_time_warping(const int *a, int n, const int *b, int m, AvTracer *t) {
  // Draw a above b: x is the time, y the value, and a is lifted clear of b.
  const int high_a = max_of(a, n);
  const int high_b = max_of(b, m);
  const int high = high_a > high_b ? high_a : high_b;
  const int lift = high + 2;
  int widest = n > m ? n : m;
  if (widest < 2) widest = 2;
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(widest - 1));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(lift + high + 1));
  av_json_put(spec, "x_label", av_str("time"));
  AvPlane *series = av_plane(t, "series", spec);
  double *line = AV_NEW(double, 2 * n);
  for (int i = 0; i < n; i++) {
    av_plane_add_labelled(series, i, a[i] + lift, i == 0 ? "a" : NULL, "dot");
    line[2 * i] = i;
    line[2 * i + 1] = a[i] + lift;
  }
  av_plane_path(series, "a", line, n, false, NULL);
  line = AV_NEW(double, 2 * m);
  for (int j = 0; j < m; j++) {
    av_plane_add_labelled(series, j, b[j], j == 0 ? "b" : NULL, "dot");
    line[2 * j] = j;
    line[2 * j + 1] = b[j];
  }
  av_plane_path(series, "b", line, m, false, NULL);

  // cost[i][j]: the cheapest warping of a[0..i] against b[0..j].
  const char **row_labels = AV_NEW(const char *, n);
  for (int i = 0; i < n; i++) {
    row_labels[i] = av_format("%d", a[i]);
  }
  const char **col_labels = AV_NEW(const char *, m);
  for (int j = 0; j < m; j++) {
    col_labels[j] = av_format("%d", b[j]);
  }
  AvGrid *cost = av_table(t, "cost", row_labels, n, col_labels, m);
  for (int i = 0; i < n; i++) {
    for (int j = 0; j < m; j++) {
      const int apart = abs(a[i] - b[j]);
      if (i == 0 && j == 0) {
        av_grid_set(cost, i, j, apart);
      } else if (i == 0) {
        const int left = av_grid_get(cost, i, j - 1);  // b runs on while a waits at its first sample
        av_grid_set(cost, i, j, apart + left);
      } else if (j == 0) {
        const int above = av_grid_get(cost, i - 1, j);
        av_grid_set(cost, i, j, apart + above);
      } else {
        const int diagonal = av_grid_get(cost, i - 1, j - 1);  // both move on
        const int above = av_grid_get(cost, i - 1, j);         // a moves on, b waits
        const int left = av_grid_get(cost, i, j - 1);          // b moves on, a waits
        av_grid_set(cost, i, j, apart + min3(diagonal, above, left));
      }
    }
  }
  av_set(t, "distance", av_int(av_grid_value(cost, n - 1, m - 1)));

  // Walk back from the corner along the cheapest steps, and join each matched pair in the picture.
  Pairs pairs = {0};
  int i = n - 1;
  int j = m - 1;
  while (true) {
    av_grid_mark(cost, i, j, "path");
    av_plane_path(series, av_format("a%d-b%d", i, j), ((double[]){i, a[i] + lift, j, b[j]}), 2, false, "path");
    av_push(&pairs, (Pair){i, j});
    if (i == 0 && j == 0) {
      break;
    }
    if (i == 0) {
      j--;
    } else if (j == 0) {
      i--;
    } else {
      const int diagonal = av_grid_value(cost, i - 1, j - 1);
      const int above = av_grid_value(cost, i - 1, j);
      const int left = av_grid_value(cost, i, j - 1);
      if (diagonal <= above && diagonal <= left) {
        i--;
        j--;
      } else if (above <= left) {
        i--;
      } else {
        j--;
      }
    }
  }
  for (int lo = 0, hi = pairs.len - 1; lo < hi; lo++, hi--) {
    Pair x = pairs.items[lo];
    pairs.items[lo] = pairs.items[hi];
    pairs.items[hi] = x;
  }
  return pairs;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *a = av_get(input, "a");
  const AvJson *b = av_get(input, "b");
  dynamic_time_warping(av_as_ints(a), av_len(a), av_as_ints(b), av_len(b), t);
}

ALGOVIZ_TOPIC("dynamic-programming/dynamic-time-warping", run);
