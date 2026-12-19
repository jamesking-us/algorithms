// Barnes-Hut: a quadtree that knows the mass and centre of mass of every square, and a force computation that
// treats a far-away square as one body.
#include "algoviz/topic.h"

// Body names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  const char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// A square of the plane, x <= px < x + size and y <= py < y + size, with the total mass of the bodies in it and
// their mass-weighted coordinate sums (whole numbers, so the tree is exact). A leaf holds at most one body; a
// square that has split holds none itself, and its four children cover it. Squares refer to each other by number.
typedef struct {
  int x;
  int y;
  int size;
  int body;
  long long mass;
  long long mass_x;
  long long mass_y;
  int children[4];
  int child_count;
} Square;

// The four corners, as 8 numbers x0, y0, ...
static const double *corners(const Square *s) {
  double *out = AV_NEW(double, 8);
  const double xy[8] = {s->x, s->y, s->x + s->size, s->y, s->x + s->size, s->y + s->size, s->x, s->y + s->size};
  memcpy(out, xy, sizeof xy);
  return out;
}

static bool holds(const Square *s, int px, int py) {
  return s->x <= px && px < s->x + s->size && s->y <= py && py < s->y + s->size;
}

typedef struct {
  AvTracer *t;
  AvPlane *plane;
  const int *xs;
  const int *ys;
  const int *masses;
  AV_VEC(Square) squares;
  int target;
  double theta;
  double arrow;
  double ax;
  double ay;
  int interactions;
} BarnesHut;

// Outline a square. The walk outlines the squares it opens or groups afresh, on top of the tree.
static void draw(BarnesHut *tree, const char *kind, int square, const char *state) {
  av_plane_path(tree->plane, av_format("%s %d", kind, square), corners(&tree->squares.items[square]), 4, true, state);
}

static int new_square(BarnesHut *tree, int x, int y, int size) {
  av_push(&tree->squares, (Square){x, y, size, -1, 0, 0, 0, {0, 0, 0, 0}, 0});
  const int number = tree->squares.len - 1;
  draw(tree, "square", number, "rejected");
  return number;
}

static void barnes_hut_init(BarnesHut *tree, AvTracer *t, AvPlane *plane, const int *xs, const int *ys,
                            const int *masses, int size) {
  memset(tree, 0, sizeof *tree);
  tree->t = t;
  tree->plane = plane;
  tree->xs = xs;
  tree->ys = ys;
  tree->masses = masses;
  new_square(tree, 0, 0, size);
}

// Which child holds the body: 0 south-west, 1 south-east, 2 north-west, 3 north-east.
static int quadrant(const BarnesHut *tree, int square, int b) {
  const Square *s = &tree->squares.items[square];
  const int half = s->size / 2;
  const int east = tree->xs[b] >= s->x + half ? 1 : 0;
  const int north = tree->ys[b] >= s->y + half ? 2 : 0;
  return east + north;
}

static void add_mass(BarnesHut *tree, int square, int b) {
  Square *s = &tree->squares.items[square];
  s->mass += tree->masses[b];
  s->mass_x += (long long)tree->masses[b] * tree->xs[b];
  s->mass_y += (long long)tree->masses[b] * tree->ys[b];
}

static void split(BarnesHut *tree, int square) {
  const int half = tree->squares.items[square].size / 2;
  for (int k = 0; k < 4; k++) {
    const int child = new_square(tree, tree->squares.items[square].x + half * (k % 2),
                                 tree->squares.items[square].y + half * (k / 2), half);
    Square *s = &tree->squares.items[square];
    s->children[s->child_count++] = child;
  }
  const int old = tree->squares.items[square].body;
  tree->squares.items[square].body = -1;
  const int child = tree->squares.items[square].children[quadrant(tree, square, old)];
  tree->squares.items[child].body = old;
  add_mass(tree, child, old);
  av_set(tree->t, "squares", av_int(tree->squares.len));
}

// Walk down from the root, adding the body's mass to every square on the way, to an empty leaf. A leaf that
// already holds a body splits, and both carry on down until they are apart.
static void insert_body(BarnesHut *tree, int b) {
  int square = 0;
  while (true) {
    add_mass(tree, square, b);
    if (tree->squares.items[square].child_count > 0) {
      square = tree->squares.items[square].children[quadrant(tree, square, b)];
    } else if (tree->squares.items[square].body == -1) {
      tree->squares.items[square].body = b;
      return;
    } else {
      split(tree, square);
      square = tree->squares.items[square].children[quadrant(tree, square, b)];
    }
  }
}

static void pull(BarnesHut *tree, long long mass, double dx, double dy) {
  const double d2 = dx * dx + dy * dy;
  tree->ax += (double)mass * dx / d2;
  tree->ay += (double)mass * dy / d2;
  tree->interactions++;
}

static void trace_pull(BarnesHut *tree) {
  const double tx = tree->xs[tree->target];
  const double ty = tree->ys[tree->target];
  const double hx = tx + tree->arrow * tree->ax;
  const double hy = ty + tree->arrow * tree->ay;
  const double xy[4] = {tx, ty, hx, hy};
  av_plane_path(tree->plane, "force", xy, 2, false, "path");
  av_set(tree->t, "interactions", av_int(tree->interactions));
}

// The bodies in a square, untraced, in tree order.
static void collect(const BarnesHut *tree, int square, AvInts *out) {
  const Square *s = &tree->squares.items[square];
  if (s->body >= 0) av_push(out, s->body);
  for (int k = 0; k < s->child_count; k++) collect(tree, s->children[k], out);
}

static void visit(BarnesHut *tree, int square) {
  const Square *s = &tree->squares.items[square];
  if (s->mass == 0 || s->body == tree->target) return;  // an empty square pulls nothing, and the target not itself
  const int tx = tree->xs[tree->target];
  const int ty = tree->ys[tree->target];
  if (s->body >= 0) {
    const int b = s->body;
    pull(tree, tree->masses[b], (double)(tree->xs[b] - tx), (double)(tree->ys[b] - ty));
    av_plane_mark(tree->plane, b, "visited");
    trace_pull(tree);
    return;
  }
  const double cx = (double)s->mass_x / (double)s->mass;
  const double cy = (double)s->mass_y / (double)s->mass;
  const double dx = cx - tx;
  const double dy = cy - ty;
  const double d2 = dx * dx + dy * dy;
  const double side = s->size;
  // Far enough when side / distance < theta; squared, so no square root is needed. A square that holds the
  // target is always opened: its centre of mass includes the target itself.
  if (!holds(s, tx, ty) && side * side < tree->theta * tree->theta * d2) {
    pull(tree, s->mass, dx, dy);
    draw(tree, "group", square, "done");
    AvInts inside = {0};
    collect(tree, square, &inside);
    av_plane_mark_all(tree->plane, inside.items, inside.len, "tree");
    const int centre = av_plane_add_labelled(tree->plane, cx, cy, NULL, "diamond");
    av_plane_mark(tree->plane, centre, "done");
    trace_pull(tree);
    return;
  }
  draw(tree, "opened", square, "frontier");
  for (int k = 0; k < s->child_count; k++) visit(tree, s->children[k]);
}

// The pull on the target: m * (dx, dy) / r^2 from every body, the two-dimensional law of gravity, with a
// far-away square standing in for all its bodies at their centre of mass.
static void force(BarnesHut *tree, int target, double theta, double arrow, double *ax, double *ay) {
  tree->target = target;
  tree->theta = theta;
  tree->arrow = arrow;
  tree->ax = 0.0;
  tree->ay = 0.0;
  tree->interactions = 0;
  visit(tree, 0);
  *ax = tree->ax;
  *ay = tree->ay;
}

static void run(const AvJson *input, AvTracer *t) {
  const int size = (int)av_get_int(input, "size");
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(size));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(size));
  AvPlane *plane = av_plane(t, "plane", spec);
  av_legend(t, "active", "Target");
  av_legend(t, "visited", "Pulls directly");
  av_legend(t, "tree", "Pulls as a group");
  av_legend(t, "frontier", "Opened");
  av_legend(t, "done", "Centre of mass");
  const AvJson *bodies = av_get(input, "bodies");
  const int n = av_len(bodies);
  int *xs = AV_NEW(int, n);
  int *ys = AV_NEW(int, n);
  int *masses = AV_NEW(int, n);
  for (int b = 0; b < n; b++) {
    xs[b] = (int)av_at_int(av_at(bodies, b), 0);
    ys[b] = (int)av_at_int(av_at(bodies, b), 1);
    masses[b] = (int)av_at_int(av_at(bodies, b), 2);
  }
  const int target = (int)av_get_int(input, "target");
  const double theta = av_get_real(input, "theta");
  av_set(t, "theta", av_real(theta));
  BarnesHut *tree = AV_NEW(BarnesHut, 1);
  barnes_hut_init(tree, t, plane, xs, ys, masses, size);
  for (int b = 0; b < n; b++) {
    // past 26 bodies the labels would crowd the picture
    const char *label = NULL;
    if (n <= 26) label = av_format("%s (%d)", name(b), masses[b]);
    av_plane_add_labelled(plane, xs[b], ys[b], label, "dot");
    insert_body(tree, b);
  }
  av_plane_mark(plane, target, "active");
  av_set(t, "direct sum", av_int(n - 1));
  const double arrow = av_get_real(input, "arrow");
  double ex = 0.0;
  double ey = 0.0;
  for (int b = 0; b < n; b++) {  // the exact sum over every other body, for comparison
    if (b == target) continue;
    const double dx = xs[b] - xs[target];
    const double dy = ys[b] - ys[target];
    const double d2 = dx * dx + dy * dy;
    ex += masses[b] * dx / d2;
    ey += masses[b] * dy / d2;
  }
  const double tx = xs[target];
  const double ty = ys[target];
  const double hx = tx + arrow * ex;
  const double hy = ty + arrow * ey;
  const double xy[4] = {tx, ty, hx, hy};
  av_plane_path(plane, "exact", xy, 2, false, "pivot");
  av_set(t, "exact x", av_real(ex));
  av_set(t, "exact y", av_real(ey));
  av_set(t, "interactions", av_int(0));
  double ax, ay;
  force(tree, target, theta, arrow, &ax, &ay);
  av_set(t, "force x", av_real(ax));
  av_set(t, "force y", av_real(ay));
}

ALGOVIZ_TOPIC("simulation/barnes-hut", run);
