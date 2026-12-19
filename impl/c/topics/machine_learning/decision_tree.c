// Decision tree: classify points by asking one "is this coordinate below that threshold?" question after another.
#include <math.h>

#include "algoviz/topic.h"

static const char *const AXES[] = {"x", "y"};

// What one node of the tree does: the test `axis < threshold`, or in a leaf (axis -1) only a prediction.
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

// The class with the most points; the earliest of several equally common.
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

// A classification tree over points of the plane, grown greedily by Gini impurity.
typedef struct {
  AvPlane *plane;
  AvNodes *tree;
  AvTracer *t;
  const int *points;
  const int *labels;
  int count;
  int classes;
  int max_depth;
  AV_VEC(Rule) rules;  // indexed by node id
  int splits;
} DecisionTree;

static double coordinate(const DecisionTree *m, int i, int axis) {
  return axis == 0 ? av_plane_x(m->plane, m->points[i]) : av_plane_y(m->plane, m->points[i]);
}

// How many of the points belong to each class.
static int *count_classes(const DecisionTree *m, const AvInts *members) {
  int *counts = AV_NEW(int, m->classes);
  for (int k = 0; k < members->len; k++) counts[m->labels[members->items[k]]]++;
  return counts;
}

// Try a threshold halfway between each two neighbouring values on each axis and keep the purest split.
//
// The impurity of a split is the Gini impurity of its two sides, weighted by their sizes.
// Of equally good splits the first one tried wins. False if every point is in the same place.
static bool best_split(DecisionTree *m, const AvInts *members, const Box *box, Rule *best) {
  bool found = false;
  double best_impurity = 0.0;
  for (int axis = 0; axis < 2; axis++) {
    double *values = AV_NEW(double, members->len);
    for (int k = 0; k < members->len; k++) values[k] = coordinate(m, members->items[k], axis);
    av_sort(values, members->len, sizeof(double), compare_reals);
    int distinct = 0;
    for (int k = 0; k < members->len; k++) {
      if (distinct == 0 || !(values[distinct - 1] == values[k])) values[distinct++] = values[k];
    }
    for (int k = 0; k + 1 < distinct; k++) {
      const double threshold = (values[k] + values[k + 1]) / 2.0;
      AvInts below = {0};
      AvInts above = {0};
      for (int j = 0; j < members->len; j++) {
        const int i = members->items[j];
        if (coordinate(m, i, axis) < threshold) {
          av_push(&below, i);
        } else {
          av_push(&above, i);
        }
      }
      const int *low = count_classes(m, &below);
      const int *high = count_classes(m, &above);
      const double impurity =
          (sum(low, m->classes) * gini(low, m->classes) + sum(high, m->classes) * gini(high, m->classes)) /
          (double)members->len;
      av_plane_path(m->plane, "candidate", boundary(axis, threshold, box), 2, false, NULL);
      av_set(m->t, "impurity", av_real(impurity));
      if (!found || impurity < best_impurity) {
        found = true;
        *best = (Rule){axis, threshold, -1};
        best_impurity = impurity;
        av_plane_path(m->plane, "best so far", boundary(axis, threshold, box), 2, false, "path");
      }
    }
  }
  if (found) {
    av_plane_path(m->plane, "candidate", NULL, 0, false, NULL);
    av_plane_path(m->plane, "best so far", NULL, 0, false, NULL);
    av_set(m->t, "impurity", av_real(best_impurity));
  }
  return found;
}

// Build the subtree for the points `members`, which all lie in `box`, and hang it under `parent`.
static AvNode *grow(DecisionTree *m, const AvInts *members, const Box *box, int depth, AvNode *parent,
                    const char *side) {
  AvTracer *t = m->t;
  const int size = members->len;
  av_enter_with(t, "grow", {"depth", av_int(depth)}, {"points", av_int(size)});
  av_plane_path(m->plane, "region", outline(box), 4, true, "active");
  const int *counts = count_classes(m, members);
  const int prediction = majority(counts, m->classes);
  Rule split = {0, 0.0, 0};
  bool has_split = false;
  if (counts[prediction] < size && depth < m->max_depth) has_split = best_split(m, members, box, &split);

  if (!has_split) {
    // A leaf: every point that arrives here is given the class most common among the training points.
    AvNode *node = av_nodes_create_label(m->tree, size, av_format("%d", prediction + 1));
    av_node_note(node, av_format("%d of %d", counts[prediction], size));
    av_node_mark(node, "done");
    av_push(&m->rules, (Rule){-1, 0.0, prediction});
    if (parent != NULL) av_node_set_child(parent, side, node);
    av_exit(t);
    return node;
  }

  const char *test = av_format("%s < %s", AXES[split.axis], decimal(split.threshold));
  AvNode *node = av_nodes_create_label(m->tree, size, test);
  av_push(&m->rules, (Rule){split.axis, split.threshold, prediction});
  if (parent != NULL) av_node_set_child(parent, side, node);
  m->splits++;
  av_plane_path(m->plane, av_format("split %d: %s", m->splits, test), boundary(split.axis, split.threshold, box), 2,
                false, NULL);

  // Points that pass the test go left, the rest go right, and each side is grown on its own.
  AvInts below = {0};
  AvInts above = {0};
  for (int k = 0; k < members->len; k++) {
    const int i = members->items[k];
    if (coordinate(m, i, split.axis) < split.threshold) {
      av_push(&below, i);
    } else {
      av_push(&above, i);
    }
  }
  if (split.axis == 0) {
    grow(m, &below, &(Box){box->x_low, split.threshold, box->y_low, box->y_high}, depth + 1, node, "left");
    grow(m, &above, &(Box){split.threshold, box->x_high, box->y_low, box->y_high}, depth + 1, node, "right");
  } else {
    grow(m, &below, &(Box){box->x_low, box->x_high, box->y_low, split.threshold}, depth + 1, node, "left");
    grow(m, &above, &(Box){box->x_low, box->x_high, split.threshold, box->y_high}, depth + 1, node, "right");
  }
  av_exit(t);
  return node;
}

// Walk from the root to a leaf, going left whenever the node's test passes. A `name` (not NULL) shows the walk.
static int predict(DecisionTree *m, AvNode *root, double x, double y, const char *name) {
  AvNode *node = root;
  while (true) {
    if (name != NULL) av_nodes_pointer(m->tree, name, node);
    const Rule *rule = &m->rules.items[av_node_id(node)];
    if (rule->axis < 0) return rule->prediction;
    const double value = rule->axis == 0 ? x : y;
    node = value < rule->threshold ? av_node_left(node) : av_node_right(node);
  }
}

// How many of the training points the tree gets wrong.
static int training_errors(DecisionTree *m, AvNode *root) {
  int wrong = 0;
  for (int i = 0; i < m->count; i++) {
    if (predict(m, root, coordinate(m, i, 0), coordinate(m, i, 1), NULL) != m->labels[i]) wrong++;
  }
  return wrong;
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
  AvNodes *tree = av_nodes(t, "tree", "tree");
  const int max_depth = (int)av_get_int(input, "max_depth");
  av_set(t, "depth limit", av_int(max_depth));

  AvInts everything = {0};
  for (int i = 0; i < count; i++) av_push(&everything, i);
  int largest = labels[0];
  for (int i = 1; i < count; i++) {
    if (labels[i] > largest) largest = labels[i];
  }
  DecisionTree model = {plane, tree, t, points, labels, count, largest + 1, max_depth, {0}, 0};
  const Box whole = {av_plane_x_min(plane), av_plane_x_max(plane), av_plane_y_min(plane), av_plane_y_max(plane)};
  AvNode *root = grow(&model, &everything, &whole, 0, NULL, "");
  av_plane_path(plane, "region", NULL, 0, false, NULL);
  av_set(t, "impurity", av_null());
  av_set(t, "training errors", av_int(training_errors(&model, root)));

  const AvJson *queries = av_get(input, "queries");
  for (int k = 0; k < av_len(queries); k++) {
    const AvJson *at = av_at(queries, k);
    const int query = av_plane_add_labelled(plane, av_at_real(at, 0), av_at_real(at, 1), "query", "diamond");
    const int answer = predict(&model, root, av_at_real(at, 0), av_at_real(at, 1), "query");
    av_plane_group(plane, query, answer);
  }
  if (av_len(queries) > 0) av_nodes_drop(tree, "query");
}

ALGOVIZ_TOPIC("machine-learning/decision-tree", run);
