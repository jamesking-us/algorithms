// Random forest: grow several small decision trees, each on its own resample of the data and its own random features, and let them vote.
#include <math.h>

#include "algoviz/topic.h"

static const char *const AXES[] = {"x", "y"};

// What one node of a tree does: the test `axis < threshold`, or in a leaf (axis -1) only a prediction.
typedef struct {
  int axis;
  double threshold;
  int prediction;
} Rule;

// The part of the plane that reaches a node.
typedef struct {
  double x_low;
  double x_high;
  double y_low;
  double y_high;
} Box;

static int sum(const int *counts, int n) {
  int total = 0;
  for (int c = 0; c < n; c++) total += counts[c];
  return total;
}

// Gini impurity: the chance that two points drawn at random from the node are of different classes.
static double gini(const int *counts, int n) {
  const int total = sum(counts, n);
  double impurity = 1.0;
  for (int c = 0; c < n; c++) {
    const double share = (double)counts[c] / total;
    impurity -= share * share;
  }
  return impurity;
}

// The class with the most votes or points; the earliest of several equally common.
static int majority(const int *counts, int n) {
  int best = 0;
  for (int c = 0; c < n; c++) {
    if (counts[c] > counts[best]) best = c;
  }
  return best;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)floor(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// The two ends of the line `axis = threshold` where it crosses the box, as x0, y0, x1, y1.
static const double *boundary(int axis, double threshold, const Box *box) {
  double *xy = AV_NEW(double, 4);
  if (axis == 0) {
    xy[0] = threshold, xy[1] = box->y_low, xy[2] = threshold, xy[3] = box->y_high;
  } else {
    xy[0] = box->x_low, xy[1] = threshold, xy[2] = box->x_high, xy[3] = threshold;
  }
  return xy;
}

static const double *outline(const Box *box) {
  double *xy = AV_NEW(double, 8);
  const double corners[8] = {box->x_low,  box->y_low,  box->x_high, box->y_low,
                             box->x_high, box->y_high, box->x_low,  box->y_high};
  memcpy(xy, corners, sizeof corners);
  return xy;
}

static int compare_reals(const void *a, const void *b) {
  const double x = *(const double *)a;
  const double y = *(const double *)b;
  return x < y ? -1 : y < x ? 1 : 0;
}

// Classification trees over points of the plane, each grown on a bootstrap sample with one random feature per split.
typedef struct {
  AvPlane *plane;
  AvNodes *nodes;
  AvTracer *t;
  const int *points;
  const int *labels;
  int count;
  int classes;
  int max_depth;
  AvPrng *prng;
  AV_VEC(Rule) rules;  // indexed by node id
  AV_VEC(AvNode *) roots;
  AvStrs lines;  // the split lines of the tree being grown
} Forest;

static AvNode *grow(Forest *f, const AvInts *members, const Box *box, int depth, AvNode *parent, const char *side);

// The node that gathers the trees' votes is not a test.
static void add_vote_node(Forest *f) { av_push(&f->rules, (Rule){-1, 0.0, 0}); }

// Grow one more tree on a bootstrap sample: n points drawn at random with replacement. Returns which were drawn.
static bool *plant(Forest *f, AvNode *vote, const Box *whole) {
  const int n = f->count;
  AvInts sample = {0};
  for (int k = 0; k < n; k++) av_push(&sample, av_prng_next_int(f->prng, n));
  bool *drawn = AV_NEW(bool, n);
  for (int k = 0; k < sample.len; k++) drawn[sample.items[k]] = true;
  // Points never drawn are "out of bag": this tree does not see them.
  AvInts out = {0};
  for (int i = 0; i < n; i++) {
    if (!drawn[i]) av_push(&out, f->points[i]);
  }
  av_plane_mark_all(f->plane, f->points, n, "idle");
  av_plane_mark_all(f->plane, out.items, out.len, "rejected");
  av_set(f->t, "out of bag", av_int(out.len));
  f->lines.len = 0;
  AvNode *root = grow(f, &sample, whole, 0, vote, av_format("tree %d", f->roots.len + 1));
  av_push(&f->roots, root);
  av_plane_path(f->plane, "region", NULL, 0, false, NULL);
  for (int k = 0; k < f->lines.len; k++) av_plane_path(f->plane, f->lines.items[k], NULL, 0, false, NULL);
  return drawn;
}

// Walk one tree from its root to a leaf, going left whenever the node's test passes. A `name` (not NULL) shows the walk.
static int predict_tree(Forest *f, AvNode *root, double x, double y, const char *name) {
  AvNode *node = root;
  while (true) {
    if (name != NULL) av_nodes_pointer(f->nodes, name, node);
    const Rule *rule = &f->rules.items[av_node_id(node)];
    if (rule->axis < 0) return rule->prediction;
    const double value = rule->axis == 0 ? x : y;
    node = value < rule->threshold ? av_node_left(node) : av_node_right(node);
  }
}

// The fraction of the trees so far that vote for class 2 at (x, y).
static double share(void *context, double x, double y) {
  Forest *f = context;
  int votes = 0;
  for (int k = 0; k < f->roots.len; k++) {
    if (predict_tree(f, f->roots.items[k], x, y, NULL) == 1) votes++;
  }
  return (double)votes / (double)f->roots.len;
}

static double coordinate(const Forest *f, int i, int axis) {
  return axis == 0 ? av_plane_x(f->plane, f->points[i]) : av_plane_y(f->plane, f->points[i]);
}

// How many of the points belong to each class, counting a point drawn twice twice.
static int *count_classes(const Forest *f, const AvInts *members) {
  int *counts = AV_NEW(int, f->classes);
  for (int k = 0; k < members->len; k++) counts[f->labels[members->items[k]]]++;
  return counts;
}

// The threshold on one axis, halfway between two neighbouring values, that leaves the purest two sides.
// Of equally good thresholds the lowest wins. False if every point has the same value on this axis.
static bool best_threshold(const Forest *f, const AvInts *members, int axis, double *best) {
  double *values = AV_NEW(double, members->len);
  for (int k = 0; k < members->len; k++) values[k] = coordinate(f, members->items[k], axis);
  av_sort(values, members->len, sizeof(double), compare_reals);
  int distinct = 0;
  for (int k = 0; k < members->len; k++) {
    if (distinct == 0 || !(values[distinct - 1] == values[k])) values[distinct++] = values[k];
  }
  bool found = false;
  double best_impurity = 0.0;
  for (int k = 0; k + 1 < distinct; k++) {
    const double threshold = (values[k] + values[k + 1]) / 2.0;
    AvInts below = {0};
    AvInts above = {0};
    for (int j = 0; j < members->len; j++) {
      const int i = members->items[j];
      if (coordinate(f, i, axis) < threshold) {
        av_push(&below, i);
      } else {
        av_push(&above, i);
      }
    }
    const int *low = count_classes(f, &below);
    const int *high = count_classes(f, &above);
    const double impurity =
        (sum(low, f->classes) * gini(low, f->classes) + sum(high, f->classes) * gini(high, f->classes)) /
        (double)members->len;
    if (!found || impurity < best_impurity) {
      found = true;
      *best = threshold;
      best_impurity = impurity;
    }
  }
  return found;
}

static AvNode *leaf(Forest *f, const AvInts *members, const int *counts, int prediction) {
  const int size = members->len;
  AvNode *node = av_nodes_create_label(f->nodes, size, av_format("%d", prediction + 1));
  av_node_note(node, av_format("%d of %d", counts[prediction], size));
  av_node_mark(node, "done");
  av_push(&f->rules, (Rule){-1, 0.0, prediction});
  return node;
}

// Build the subtree for the sample `members`, which all lie in `box`, and hang it under `parent`.
static AvNode *grow(Forest *f, const AvInts *members, const Box *box, int depth, AvNode *parent, const char *side) {
  AvTracer *t = f->t;
  const int size = members->len;
  av_enter_with(t, "grow", {"depth", av_int(depth)}, {"points", av_int(size)});
  av_plane_path(f->plane, "region", outline(box), 4, true, "active");
  const int *counts = count_classes(f, members);
  const int prediction = majority(counts, f->classes);
  int axis = 0;
  double threshold = 0.0;
  bool has_threshold = false;
  if (counts[prediction] < size && depth < f->max_depth) {
    // The random part of a random forest: this split may only look at one feature, drawn at random.
    axis = av_prng_next_int(f->prng, 2);
    av_set(t, "feature", av_str(AXES[axis]));
    has_threshold = best_threshold(f, members, axis, &threshold);
  }
  if (!has_threshold) {
    AvNode *node = leaf(f, members, counts, prediction);
    av_node_set_child(parent, side, node);
    av_exit(t);
    return node;
  }

  const char *test = av_format("%s < %s", AXES[axis], decimal(threshold));
  AvNode *node = av_nodes_create_label(f->nodes, size, test);
  av_push(&f->rules, (Rule){axis, threshold, prediction});
  av_node_set_child(parent, side, node);
  const char *name = av_format("tree %d: %s", f->roots.len + 1, test);
  av_push(&f->lines, name);
  av_plane_path(f->plane, name, boundary(axis, threshold, box), 2, false, NULL);

  AvInts below = {0};
  AvInts above = {0};
  for (int k = 0; k < members->len; k++) {
    const int i = members->items[k];
    if (coordinate(f, i, axis) < threshold) {
      av_push(&below, i);
    } else {
      av_push(&above, i);
    }
  }
  if (axis == 0) {
    grow(f, &below, &(Box){box->x_low, threshold, box->y_low, box->y_high}, depth + 1, node, "left");
    grow(f, &above, &(Box){threshold, box->x_high, box->y_low, box->y_high}, depth + 1, node, "right");
  } else {
    grow(f, &below, &(Box){box->x_low, box->x_high, box->y_low, threshold}, depth + 1, node, "left");
    grow(f, &above, &(Box){box->x_low, box->x_high, threshold, box->y_high}, depth + 1, node, "right");
  }
  av_exit(t);
  return node;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int count = av_len(items);
  int *points = AV_NEW(int, count);
  int *labels = AV_NEW(int, count);
  for (int i = 0; i < count; i++) {
    const AvJson *item = av_at(items, i);
    const int label = (int)av_at_int(item, 2);
    const int point = av_plane_add(plane, av_at_real(item, 0), av_at_real(item, 1));
    av_plane_group(plane, point, label);
    points[i] = point;
    labels[i] = label;
  }
  const int trees = (int)av_get_int(input, "trees");
  AvNodes *nodes = av_nodes(t, "forest", "tree");
  const AvJson *queries = av_get(input, "queries");
  const int query_count = av_len(queries);
  const char **rows = AV_NEW(const char *, query_count + 1);
  for (int q = 0; q < query_count; q++) rows[q] = av_format("query %d", q + 1);
  const char **columns = AV_NEW(const char *, trees + 1);
  for (int k = 0; k < trees; k++) columns[k] = av_format("tree %d", k + 1);
  columns[trees] = "forest";
  AvGrid *votes = av_table(t, "votes", rows, query_count, columns, trees + 1);
  const int max_depth = (int)av_get_int(input, "max_depth");
  av_set(t, "depth limit", av_int(max_depth));

  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  int largest = labels[0];
  for (int i = 1; i < count; i++) {
    if (labels[i] > largest) largest = labels[i];
  }
  Forest forest = {plane, nodes, t, points, labels, count, largest + 1, max_depth, &prng, {0}, {0}, {0}};
  AvNode *vote = av_nodes_create_label(nodes, trees, "vote");
  add_vote_node(&forest);
  const Box whole = {av_plane_x_min(plane), av_plane_x_max(plane), av_plane_y_min(plane), av_plane_y_max(plane)};
  bool **in_bag = AV_NEW(bool *, trees);
  for (int k = 0; k < trees; k++) {
    av_set(t, "tree", av_int(k + 1));
    in_bag[k] = plant(&forest, vote, &whole);
    av_plane_field(plane, 21, 21, share, &forest, false);
  }
  av_plane_mark_all(plane, points, count, "idle");
  av_set(t, "feature", av_null());

  // Each point is judged by the trees that never saw it: an honest estimate of the error on new data.
  int wrong = 0;
  int judged = 0;
  for (int i = 0; i < count; i++) {
    int *ballot = AV_NEW(int, forest.classes);
    for (int k = 0; k < trees; k++) {
      if (!in_bag[k][i]) {
        ballot[predict_tree(&forest, forest.roots.items[k], av_plane_x(plane, points[i]), av_plane_y(plane, points[i]),
                            NULL)]++;
      }
    }
    if (sum(ballot, forest.classes) > 0) {
      judged++;
      if (majority(ballot, forest.classes) != labels[i]) wrong++;
    }
  }
  av_set(t, "out of bag", av_null());
  av_set(t, "out-of-bag errors", av_str(av_format("%d of %d", wrong, judged)));

  for (int q = 0; q < query_count; q++) {
    const double x = av_at_real(av_at(queries, q), 0);
    const double y = av_at_real(av_at(queries, q), 1);
    const int query = av_plane_add_labelled(plane, x, y, av_format("query %d", q + 1), "diamond");
    int *ballot = AV_NEW(int, forest.classes);
    for (int k = 0; k < trees; k++) {
      const int choice = predict_tree(&forest, forest.roots.items[k], x, y, "query");
      av_grid_set(votes, q, k, choice + 1);
      ballot[choice]++;
    }
    const int winner = majority(ballot, forest.classes);
    av_grid_set(votes, q, trees, winner + 1);
    av_grid_mark(votes, q, trees, "done");
    av_plane_group(plane, query, winner);
  }
  if (query_count > 0) av_nodes_drop(nodes, "query");
}

ALGOVIZ_TOPIC("machine-learning/random-forest", run);
