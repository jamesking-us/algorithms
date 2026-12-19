// Isolation forest: cut the plane at random until every point stands alone; the points that are cut off soonest are the anomalies.
//
// Each tree picks a coordinate at random and a cut at random between the smallest and largest value of that
// coordinate, splits the points in two, and carries on in each half. A point far from the rest is likely to be
// separated by one of the first cuts; a point in a dense cluster needs many. The number of cuts it takes, the
// path length, averaged over several trees and compared with what a random point of a sample this size would
// need, gives the anomaly score 2^-(average / c(n)): near 1 for anomalies, near 1/2 or below for ordinary points.
#include "algoviz/topic.h"

static const double EULER = 0.5772156649015329;
static const double LN2 = 0.6931471805599453;

// c(n): the average path length of an unsuccessful search in a binary search tree of n points.
static double average_path(int n) {
  if (n <= 1) return 0.0;
  const double harmonic = av_log(n - 1.0) + EULER;
  return 2.0 * harmonic - 2.0 * (n - 1.0) / n;
}

// A region of the plane: x_lo, x_hi, y_lo, y_hi.
typedef struct {
  double v[4];
} Box;

typedef struct {
  AvPlane *plane;
  AvGrid *lengths;
  const int *points;
  AvPrng prng;
  int max_depth;
  int cuts;  // cuts drawn in the current tree
} Forest;

static double coordinate(const Forest *forest, int i, int axis) {
  const int p = forest->points[i];
  return axis == 0 ? av_plane_x(forest->plane, p) : av_plane_y(forest->plane, p);
}

// Show the cut as a segment across the box it splits.
static void draw(Forest *forest, int axis, double cut, const Box *box) {
  forest->cuts++;
  double ends[4];
  if (axis == 0) {
    ends[0] = cut, ends[1] = box->v[2], ends[2] = cut, ends[3] = box->v[3];
  } else {
    ends[0] = box->v[0], ends[1] = cut, ends[2] = box->v[1], ends[3] = cut;
  }
  av_plane_path(forest->plane, av_format("cut %d", forest->cuts), ends, 2, false, NULL);
}

// The points that reached this leaf: their path length is the depth, plus c(size) if several remain.
static void leaf(Forest *forest, int tree, const AvInts *members, int depth) {
  const double length = depth + average_path(members->len);
  for (int k = 0; k < members->len; k++) {
    const int i = members->items[k];
    av_plane_probe(forest->plane, forest->points[i]);
    av_grid_set_real(forest->lengths, i, tree, length);
  }
}

// Isolate the points `members` (indices into the data) inside the box.
static void grow(Forest *forest, int tree, const AvInts *members, const Box *box, int depth) {
  if (members->len == 1 || depth == forest->max_depth) {
    leaf(forest, tree, members, depth);
    return;
  }
  double lo[2];
  double hi[2];
  for (int axis = 0; axis < 2; axis++) {
    lo[axis] = coordinate(forest, members->items[0], axis);
    hi[axis] = lo[axis];
    for (int k = 0; k < members->len; k++) {
      const double value = coordinate(forest, members->items[k], axis);
      if (value < lo[axis]) lo[axis] = value;
      if (hi[axis] < value) hi[axis] = value;
    }
  }
  if (lo[0] == hi[0] && lo[1] == hi[1]) {
    leaf(forest, tree, members, depth);  // identical points: no cut can separate them
    return;
  }
  int axis = av_prng_next_int(&forest->prng, 2);
  if (lo[axis] == hi[axis]) axis = 1 - axis;  // every point has the same value here: cut the other way
  const double cut = lo[axis] + av_prng_next_double(&forest->prng) * (hi[axis] - lo[axis]);
  draw(forest, axis, cut, box);
  AvInts left = {0};
  AvInts right = {0};
  for (int k = 0; k < members->len; k++) {
    const int i = members->items[k];
    if (coordinate(forest, i, axis) < cut) {
      av_push(&left, i);
    } else {
      av_push(&right, i);
    }
  }
  Box left_box = *box;
  Box right_box = *box;
  left_box.v[2 * axis + 1] = cut;
  right_box.v[2 * axis] = cut;
  if (left.len > 0) grow(forest, tree, &left, &left_box, depth + 1);
  if (right.len > 0) grow(forest, tree, &right, &right_box, depth + 1);
}

// Remove the cuts of the tree just finished.
static void clear_cuts(Forest *forest) {
  for (int k = 1; k <= forest->cuts; k++) av_plane_path(forest->plane, av_format("cut %d", k), NULL, 0, false, NULL);
  forest->cuts = 0;
}

// Grow the trees, then score every point from its average path length. Returns the scores.
static double *isolation_forest(AvPlane *plane, AvGrid *lengths, AvTracer *t, const int *points, int n, int trees,
                                uint64_t seed, int max_depth, double threshold) {
  Forest forest = {plane, lengths, points, av_prng(seed), max_depth, 0};
  const Box whole = {{av_plane_x_min(plane), av_plane_x_max(plane), av_plane_y_min(plane), av_plane_y_max(plane)}};
  AvInts everyone = {0};
  for (int i = 0; i < n; i++) av_push(&everyone, i);
  for (int tree = 0; tree < trees; tree++) {
    av_set(t, "tree", av_int(tree + 1));
    if (tree > 0) clear_cuts(&forest);
    grow(&forest, tree, &everyone, &whole, 0);
  }
  const double norm = average_path(n);
  av_set(t, "c(n)", av_real(norm));
  double *scores = AV_NEW(double, n);
  for (int i = 0; i < n; i++) {
    double total = 0.0;
    for (int tree = 0; tree < trees; tree++) total += av_grid_real_value(lengths, i, tree);
    const double mean = total / trees;
    av_grid_set_real(lengths, i, trees, mean);
    const double score = norm > 0.0 ? av_exp(-mean / norm * LN2) : 0.5;
    av_grid_set_real(lengths, i, trees + 1, score);
    scores[i] = score;
    if (score > threshold) {
      av_plane_mark(plane, points[i], "target");
      av_grid_mark(lengths, i, trees + 1, "target");
    }
  }
  return scores;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Anomaly");
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *given = av_get(input, "points");
  const int n = av_len(given);
  const char **names = AV_NEW(const char *, n);
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    const AvJson *item = av_at(given, i);
    names[i] = av_format("%c", (char)('A' + i));
    points[i] = av_plane_add_labelled(plane, av_at_real(item, 0), av_at_real(item, 1), names[i], "dot");
  }
  const int trees = (int)av_get_int(input, "trees");
  const char **columns = AV_NEW(const char *, trees + 2);
  for (int k = 0; k < trees; k++) columns[k] = av_format("tree %d", k + 1);
  columns[trees] = "mean";
  columns[trees + 1] = "score";
  AvGrid *lengths = av_table(t, "path lengths", names, n, columns, trees + 2);
  isolation_forest(plane, lengths, t, points, n, trees, (uint64_t)av_get_int(input, "seed"),
                   (int)av_get_int(input, "max_depth"), av_get_real(input, "threshold"));
}

ALGOVIZ_TOPIC("machine-learning/isolation-forest", run);
