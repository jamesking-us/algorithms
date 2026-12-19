// Box stacking: the tallest stack of boxes, each base strictly smaller in both directions than the one below.
//
// Every box may be used in any of its three rotations, as often as wanted. Sort the rotations by base,
// widest first, and the problem becomes a longest increasing subsequence weighted by height.
#include "algoviz/topic.h"

enum { HEIGHT = 0, WIDTH = 1, DEPTH = 2, BEST = 3 };  // the columns of the table

typedef struct {
  int height;
  int width;
  int depth;
  const char *name;
} Rotation;

// Widest base first, then deepest.
static int by_base(const void *a, const void *b) {
  const Rotation *x = a;
  const Rotation *y = b;
  if (x->width != y->width) return x->width > y->width ? -1 : 1;
  return (x->depth < y->depth) - (x->depth > y->depth);
}

// Each box three ways up, with width <= depth, widest base first.
// The rotations of box A are called A1, A2 and A3. Returns them and writes their count to *count.
static Rotation *rotations(const AvJson *boxes, int *count) {
  const int n = av_len(boxes);
  Rotation *found = AV_NEW(Rotation, 3 * n);
  for (int b = 0; b < n; b++) {
    const AvJson *box = av_at(boxes, b);
    const int x = (int)av_at_int(box, 0);
    const int y = (int)av_at_int(box, 1);
    const int z = (int)av_at_int(box, 2);
    const int ways[3][3] = {{x, y, z}, {y, x, z}, {z, x, y}};
    for (int r = 0; r < 3; r++) {
      const int p = ways[r][1];
      const int q = ways[r][2];
      found[3 * b + r] = (Rotation){ways[r][0], p < q ? p : q, p > q ? p : q, av_format("%c%d", (char)('A' + b), r + 1)};
    }
  }
  // Stable: rotations with the same base keep the order in which they were made.
  av_sort(found, 3 * n, sizeof found[0], by_base);
  *count = 3 * n;
  return found;
}

// Fill in the tallest stack with each rotation on top. Return the rows of a tallest stack, bottom first.
static AvInts box_stacking(AvGrid *table, AvTracer *t) {
  const int n = av_grid_rows(table);
  int *below = AV_NEW(int, n);  // the rotation under row i in its tallest stack, or -1 if it stands on the floor
  for (int i = 0; i < n; i++) below[i] = -1;
  for (int i = 0; i < n; i++) {
    int height = av_grid_get(table, i, HEIGHT);
    int width = av_grid_get(table, i, WIDTH);
    int depth = av_grid_get(table, i, DEPTH);
    int best = height;  // on the floor
    for (int j = 0; j < i; j++) {  // only rows above have a wider base
      int below_width = av_grid_get(table, j, WIDTH);
      int below_depth = av_grid_get(table, j, DEPTH);
      if (below_width > width && below_depth > depth) {
        int candidate = av_grid_get(table, j, BEST) + height;  // on top of the best stack ending in rotation j
        if (candidate > best) {
          best = candidate;
          below[i] = j;
        }
      }
    }
    av_grid_set(table, i, BEST, best);
  }

  int top = 0;
  for (int i = 1; i < n; i++) {
    if (av_grid_value(table, i, BEST) > av_grid_value(table, top, BEST)) {
      top = i;
    }
  }
  av_set(t, "tallest", av_int(av_grid_value(table, top, BEST)));

  AvInts stack = {0};
  int k = top;
  while (k != -1) {
    for (int c = 0; c < 4; c++) {
      av_grid_mark(table, k, c, "path");
    }
    av_push(&stack, k);
    k = below[k];
  }
  for (int lo = 0, hi = stack.len - 1; lo < hi; lo++, hi--) {
    int x = stack.items[lo];
    stack.items[lo] = stack.items[hi];
    stack.items[hi] = x;
  }
  return stack;
}

// Draw the stack from the side: each box as a rectangle as wide as its base, centred.
static void draw(AvGrid *table, const char *const *names, AvInts stack, AvTracer *t) {
  const int reach = av_grid_value(table, stack.items[0], WIDTH) / 2 + 1;  // the bottom box is the widest
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(-reach));
  av_json_put(spec, "x_max", av_int(reach));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(av_grid_value(table, av_last(&stack), BEST)));
  av_json_put(spec, "x_label", av_str("width"));
  av_json_put(spec, "y_label", av_str("height"));
  AvPlane *plane = av_plane(t, "stack", spec);
  int floor = 0;
  for (int s = 0; s < stack.len; s++) {
    const int k = stack.items[s];
    const double half = av_grid_value(table, k, WIDTH) / 2.0;
    const int top = floor + av_grid_value(table, k, HEIGHT);
    av_plane_path(plane, names[k], ((double[]){-half, floor, half, floor, half, top, -half, top}), 4, true, "path");
    floor = top;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  int n;
  Rotation *found = rotations(av_get(input, "boxes"), &n);
  AvJson *values = av_json_array();
  const char **names = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    AvJson *row = av_json_push(values, av_json(av_json_array()));
    av_json_push(row, av_int(found[k].height));
    av_json_push(row, av_int(found[k].width));
    av_json_push(row, av_int(found[k].depth));
    av_json_push(row, av_null());
    names[k] = found[k].name;
  }
  AvJson *spec = av_json_object();
  av_json_put(spec, "values", av_json(values));
  av_json_put(spec, "row_labels", av_str_list(names, n));
  av_json_put(spec, "col_labels", av_str_list(((const char *[]){"height", "width", "depth", "tallest stack"}), 4));
  AvGrid *table = av_grid(t, "boxes", spec);
  AvInts stack = box_stacking(table, t);
  draw(table, names, stack, t);
}

ALGOVIZ_TOPIC("dynamic-programming/box-stacking", run);
