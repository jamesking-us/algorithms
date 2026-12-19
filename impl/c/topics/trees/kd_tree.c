// A k-d tree in two dimensions: split at the median on x, then on y, and search by pruning whole cells.
#include <stdlib.h>

#include "algoviz/topic.h"

enum { X = 0, Y = 1 };
enum { STEPS = 36 };  // corners of the polygon drawn for a circle
static const double TURN = 6.283185307179586 / STEPS;

// x_lo, y_lo, x_hi, y_hi
typedef struct {
  int v[4];
} Box;

// A line through a few positions, as x0, y0, x1, y1, ...
typedef struct {
  double *xy;
  int n;
} Line;

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// A two-position line.
static Line segment(int x0, int y0, int x1, int y1) {
  Line line = {AV_NEW(double, 4), 2};
  line.xy[0] = (double)x0;
  line.xy[1] = (double)y0;
  line.xy[2] = (double)x1;
  line.xy[3] = (double)y1;
  return line;
}

// A circle around (cx, cy) through (px, py), as a polygon: no square root is needed.
static Line circle(double cx, double cy, double px, double py) {
  const double dx = px - cx;
  const double dy = py - cy;
  Line corners = {AV_NEW(double, 2 * STEPS), STEPS};
  for (int k = 0; k < STEPS; k++) {
    const double c = av_cos(k * TURN);
    const double s = av_sin(k * TURN);
    corners.xy[2 * k] = cx + (dx * c - dy * s);
    corners.xy[2 * k + 1] = cy + (dx * s + dy * c);
  }
  return corners;
}

// Points in a 2-d tree. A node at even depth splits its cell with a vertical line through its
// point and compares x; a node at odd depth splits with a horizontal line and compares y. Points
// on the low side of the line (equal coordinates included) are in the left subtree, points on
// the high side in the right subtree.
typedef struct {
  AvTracer *t;
  AvPlane *plane;
  const int *xs;
  const int *ys;
  AvNodes *nodes;
  AvNode *root;
  AvInts point;  // the point each node holds, by node number
  AvInts axis;   // the coordinate each node compares
  AV_VEC(Line) line;  // each node's splitting line, for drawing
  int measured;
  int pruned;
  int best;
  int best_d2;
} KdTree;

static int coord(const KdTree *tree, int p, int axis) { return axis == X ? tree->xs[p] : tree->ys[p]; }

// A point with its sort key: the coordinate, then the other coordinate, then its number.
typedef struct {
  int first;
  int second;
  int p;
} Keyed;

static int compare_keyed(const void *a, const void *b) {
  const Keyed *x = a;
  const Keyed *y = b;
  if (x->first != y->first) return x->first < y->first ? -1 : 1;
  if (x->second != y->second) return x->second < y->second ? -1 : 1;
  return (x->p > y->p) - (x->p < y->p);
}

// -- building ---------------------------------------------------------------------

// Make the subtree for the points in one cell and hang it from `parent` on `side`.
static AvNode *build_cell(KdTree *tree, const int *points, int n, int depth, Box box, AvNode *parent,
                          const char *side) {
  if (n == 0) return NULL;
  const int axis = depth % 2;
  av_plane_mark_all(tree->plane, points, n, "frontier");
  // The median in this coordinate; ties are broken by the other coordinate, then by number.
  Keyed *keyed = AV_NEW(Keyed, n);
  for (int i = 0; i < n; i++) {
    keyed[i] = (Keyed){coord(tree, points[i], axis), coord(tree, points[i], 1 - axis), points[i]};
  }
  av_sort(keyed, n, sizeof keyed[0], compare_keyed);
  int *ordered = AV_NEW(int, n);
  for (int i = 0; i < n; i++) ordered[i] = keyed[i].p;
  const int middle = n / 2;
  const int p = ordered[middle];
  av_plane_mark(tree->plane, p, "pivot");
  const int x_lo = box.v[0], y_lo = box.v[1], x_hi = box.v[2], y_hi = box.v[3];
  Line line;
  Box low_box;
  Box high_box;
  if (axis == X) {
    line = segment(tree->xs[p], y_lo, tree->xs[p], y_hi);
    low_box = (Box){{x_lo, y_lo, tree->xs[p], y_hi}};
    high_box = (Box){{tree->xs[p], y_lo, x_hi, y_hi}};
  } else {
    line = segment(x_lo, tree->ys[p], x_hi, tree->ys[p]);
    low_box = (Box){{x_lo, y_lo, x_hi, tree->ys[p]}};
    high_box = (Box){{x_lo, tree->ys[p], x_hi, y_hi}};
  }
  av_plane_path(tree->plane, av_format("split %s", name(p)), line.xy, line.n, false, NULL);

  AvNode *node = av_nodes_create_label(tree->nodes, p, name(p));
  av_node_note(node, axis == X ? "x" : "y");
  av_push(&tree->point, p);
  av_push(&tree->axis, axis);
  av_push(&tree->line, line);
  if (parent != NULL) av_node_set_child(parent, side, node);
  av_plane_mark(tree->plane, p, "done");

  build_cell(tree, ordered, middle, depth + 1, low_box, node, "left");
  build_cell(tree, ordered + middle + 1, n - middle - 1, depth + 1, high_box, node, "right");
  return node;
}

// Build the tree over the points. `box` is the plane: x_lo, y_lo, x_hi, y_hi.
static void build(KdTree *tree, const int *points, int n, Box box) {
  tree->root = build_cell(tree, points, n, 0, box, NULL, "");
  av_nodes_pointer(tree->nodes, "root", tree->root);
}

static int distance2(const KdTree *tree, int p, int qx, int qy) {
  const int dx = tree->xs[p] - qx;
  const int dy = tree->ys[p] - qy;
  return dx * dx + dy * dy;
}

// The points of a subtree, untraced.
static void collect(const KdTree *tree, AvNode *node, AvInts *out) {
  if (node == NULL) return;
  av_push(out, tree->point.items[av_node_id(node)]);
  collect(tree, av_node_left(node), out);
  collect(tree, av_node_right(node), out);
}

// Skip a whole subtree: none of its points is looked at.
static void prune(KdTree *tree, AvNode *node) {
  if (node == NULL) return;
  AvInts skipped = {0};
  collect(tree, node, &skipped);
  av_nodes_pointer(tree->nodes, "cur", node);
  av_node_mark(node, "rejected");
  av_plane_mark_all(tree->plane, skipped.items, skipped.len, "rejected");
  tree->pruned += skipped.len;
  av_set(tree->t, "skipped", av_int(tree->pruned));
}

// -- nearest neighbour ------------------------------------------------------------

static void nearest_in(KdTree *tree, AvNode *node, int q, int qx, int qy) {
  if (node == NULL) return;
  const int p = tree->point.items[av_node_id(node)];
  const int axis = tree->axis.items[av_node_id(node)];
  av_nodes_pointer(tree->nodes, "cur", node);
  av_plane_pair(tree->plane, q, p);
  const int d2 = distance2(tree, p, qx, qy);
  tree->measured++;
  av_set(tree->t, "measured", av_int(tree->measured));
  if (tree->best < 0 || d2 < tree->best_d2) {
    if (tree->best >= 0) av_plane_mark(tree->plane, tree->best, "visited");
    tree->best = p;
    tree->best_d2 = d2;
    av_plane_mark(tree->plane, p, "path");
    Line best = segment(qx, qy, tree->xs[p], tree->ys[p]);
    av_plane_path(tree->plane, "best", best.xy, best.n, false, "path");
    Line reach = circle(qx, qy, tree->xs[p], tree->ys[p]);
    av_plane_path(tree->plane, "reach", reach.xy, reach.n, true, "frontier");
    av_set(tree->t, "best", av_str(name(p)));
    av_set(tree->t, "best d²", av_int(d2));
  } else {
    av_plane_mark(tree->plane, p, "visited");
  }
  av_node_mark(node, "visited");

  // Search the side of the line the query is on first: the best is most likely there.
  const int gap = (axis == X ? qx : qy) - coord(tree, p, axis);
  AvNode *nearer = gap < 0 ? av_node_left(node) : av_node_right(node);
  AvNode *farther = gap < 0 ? av_node_right(node) : av_node_left(node);
  nearest_in(tree, nearer, q, qx, qy);
  if (farther == NULL) return;
  // The far side can only hold a nearer point if the line is nearer than the best so far.
  av_nodes_pointer(tree->nodes, "cur", node);
  const Line line = tree->line.items[av_node_id(node)];
  const char *split = av_format("split %s", name(p));
  av_plane_path(tree->plane, split, line.xy, line.n, false, "active");
  const int distance = abs(gap);
  if (gap * gap < tree->best_d2) {
    av_notef(tree->t, "The line through %s is %d away: %d² = %d < %d, the best d², so a nearer point may lie beyond it",
             name(p), distance, distance, gap * gap, tree->best_d2);
    av_plane_path(tree->plane, split, line.xy, line.n, false, NULL);
    nearest_in(tree, farther, q, qx, qy);
  } else {
    av_notef(tree->t, "The line through %s is %d away: %d² = %d ≥ %d, the best d², so skip everything beyond it",
             name(p), distance, distance, gap * gap, tree->best_d2);
    av_plane_path(tree->plane, split, line.xy, line.n, false, NULL);
    prune(tree, farther);
  }
}

// The point nearest to (qx, qy), which is point `q` of the plane. Squared distances only.
static int nearest(KdTree *tree, int q, int qx, int qy) {
  tree->best = -1;
  tree->best_d2 = 0;
  nearest_in(tree, tree->root, q, qx, qy);
  av_nodes_drop(tree->nodes, "cur");
  return tree->best;
}

// -- range search -----------------------------------------------------------------

static void search_in(KdTree *tree, AvNode *node, Box box, AvInts *found) {
  if (node == NULL) return;
  const int p = tree->point.items[av_node_id(node)];
  const int axis = tree->axis.items[av_node_id(node)];
  const int x_lo = box.v[0], y_lo = box.v[1], x_hi = box.v[2], y_hi = box.v[3];
  av_nodes_pointer(tree->nodes, "cur", node);
  av_plane_probe(tree->plane, p);
  tree->measured++;
  av_set(tree->t, "measured", av_int(tree->measured));
  if (x_lo <= tree->xs[p] && tree->xs[p] <= x_hi && y_lo <= tree->ys[p] && tree->ys[p] <= y_hi) {
    av_push(found, p);
    av_plane_mark(tree->plane, p, "path");
    av_node_mark(node, "path");
    av_set(tree->t, "found", av_int(found->len));
  } else {
    av_plane_mark(tree->plane, p, "visited");
    av_node_mark(node, "visited");
  }
  // The left subtree is on the low side of the line, the right subtree on the high side.
  const int c = coord(tree, p, axis);
  const int lo = axis == X ? x_lo : y_lo;
  const int hi = axis == X ? x_hi : y_hi;
  if (lo <= c) {
    search_in(tree, av_node_left(node), box, found);
  } else {
    prune(tree, av_node_left(node));
  }
  if (c <= hi) {
    search_in(tree, av_node_right(node), box, found);
  } else {
    prune(tree, av_node_right(node));
  }
}

// Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.
static AvInts search(KdTree *tree, Box box) {
  AvInts found = {0};
  search_in(tree, tree->root, box, &found);
  av_nodes_drop(tree->nodes, "cur");
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *spec = av_get(input, "plane");
  AvPlane *plane = av_plane(t, "plane", spec);
  const AvJson *input_points = av_get(input, "points");
  int n = av_len(input_points);
  int *xs = AV_NEW(int, n);
  int *ys = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    xs[i] = (int)av_at_int(av_at(input_points, i), 0);
    ys[i] = (int)av_at_int(av_at(input_points, i), 1);
  }
  int *points = AV_NEW(int, n);
  for (int i = 0; i < n; i++) points[i] = av_plane_add_labelled(plane, xs[i], ys[i], name(i), "dot");
  KdTree tree = {t, plane, xs, ys, av_nodes(t, "tree", "tree"), NULL, {0}, {0}, {0}, 0, 0, -1, 0};
  build(&tree, points, n,
        (Box){{(int)av_get_int(spec, "x_min"), (int)av_get_int(spec, "y_min"), (int)av_get_int(spec, "x_max"),
               (int)av_get_int(spec, "y_max")}});
  av_set(t, "points", av_int(n));

  if (av_has(input, "nearest")) {
    const int qx = (int)av_at_int(av_get(input, "nearest"), 0);
    const int qy = (int)av_at_int(av_get(input, "nearest"), 1);
    av_plane_mark_all(plane, points, n, "idle");
    const int q = av_plane_add_labelled(plane, qx, qy, "q", "diamond");
    av_plane_mark(plane, q, "target");
    nearest(&tree, q, qx, qy);
  }
  if (av_has(input, "range")) {
    const AvJson *range = av_get(input, "range");
    const Box box = {{(int)av_at_int(range, 0), (int)av_at_int(range, 1), (int)av_at_int(range, 2),
                      (int)av_at_int(range, 3)}};
    av_plane_mark_all(plane, points, n, "idle");
    double corners[] = {box.v[0], box.v[1], box.v[2], box.v[1], box.v[2], box.v[3], box.v[0], box.v[3]};
    av_plane_path(plane, "range", corners, 4, true, "target");
    search(&tree, box);
  }
}

ALGOVIZ_TOPIC("trees/kd-tree", run);
