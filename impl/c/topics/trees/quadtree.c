// A point-region (bucket) quadtree: squares that split into four when they hold too many points, and a range search that skips squares.
#include "algoviz/topic.h"

// x_lo, y_lo, x_hi, y_hi
typedef struct {
  int v[4];
} Box;

// Point names: A, B, ..., Z, then A1, B1, ...
static const char *name(int i) {
  char letter = (char)('A' + i % 26);
  return i < 26 ? av_format("%c", letter) : av_format("%c%d", letter, i / 26);
}

// A square of the plane: x <= px < x + size and y <= py < y + size. A leaf holds up to
// `capacity` points. A square that has split holds none itself: its four children, south-west,
// south-east, north-west and north-east, cover it exactly. Squares refer to each other by number.
typedef struct {
  int x;
  int y;
  int size;
  int depth;
  AvInts points;
  AvInts children;
} Square;

typedef struct {
  AvTracer *t;
  AvPlane *plane;
  const int *xs;
  const int *ys;
  int capacity;
  AV_VEC(Square) squares;
  int deepest;
  int looked;
} Quadtree;

static void draw(Quadtree *tree, int square, const char *state) {
  const Square *s = &tree->squares.items[square];
  double corners[] = {s->x, s->y, s->x + s->size, s->y, s->x + s->size, s->y + s->size, s->x, s->y + s->size};
  av_plane_path(tree->plane, av_format("square %d", square), corners, 4, true, state);
}

static int new_square(Quadtree *tree, int x, int y, int size, int depth) {
  av_push(&tree->squares, (Square){x, y, size, depth, {0}, {0}});
  const int number = tree->squares.len - 1;
  draw(tree, number, NULL);
  return number;
}

// Which child holds the point: 0 south-west, 1 south-east, 2 north-west, 3 north-east.
static int quadrant(const Quadtree *tree, int square, int p) {
  const Square *s = &tree->squares.items[square];
  const int half = s->size / 2;
  const int east = tree->xs[p] >= s->x + half ? 1 : 0;
  const int north = tree->ys[p] >= s->y + half ? 2 : 0;
  return east + north;
}

// Give a full square four children and hand its points down to them.
static void split(Quadtree *tree, int square) {
  const int half = tree->squares.items[square].size / 2;
  av_notef(tree->t, "The square at (%d, %d) is full: split it into four of side %d", tree->squares.items[square].x,
           tree->squares.items[square].y, half);
  for (int k = 0; k < 4; k++) {
    const int x = tree->squares.items[square].x + half * (k % 2);
    const int y = tree->squares.items[square].y + half * (k / 2);
    const int child = new_square(tree, x, y, half, tree->squares.items[square].depth + 1);
    av_push(&tree->squares.items[square].children, child);
  }
  const AvInts points = tree->squares.items[square].points;
  for (int i = 0; i < points.len; i++) {
    const int q = points.items[i];
    av_push(&tree->squares.items[tree->squares.items[square].children.items[quadrant(tree, square, q)]].points, q);
  }
  tree->squares.items[square].points.len = 0;
  if (tree->squares.items[square].depth + 1 > tree->deepest) tree->deepest = tree->squares.items[square].depth + 1;
  av_set(tree->t, "squares", av_int(tree->squares.len));
  av_set(tree->t, "depth", av_int(tree->deepest));
}

// Walk down to the leaf whose square holds the point; split it while it is full.
static void insert(Quadtree *tree, int p) {
  int square = 0;
  while (tree->squares.items[square].children.len > 0) {
    square = tree->squares.items[square].children.items[quadrant(tree, square, p)];
  }
  draw(tree, square, "active");
  while (tree->squares.items[square].points.len == tree->capacity) {
    split(tree, square);
    draw(tree, square, NULL);
    square = tree->squares.items[square].children.items[quadrant(tree, square, p)];
    draw(tree, square, "active");
  }
  av_push(&tree->squares.items[square].points, p);
  av_plane_mark(tree->plane, p, "done");
  draw(tree, square, NULL);
}

// The points in a square, untraced.
static void collect(const Quadtree *tree, int square, AvInts *out) {
  const Square *s = &tree->squares.items[square];
  for (int i = 0; i < s->points.len; i++) av_push(out, s->points.items[i]);
  for (int i = 0; i < s->children.len; i++) collect(tree, s->children.items[i], out);
}

static void search_in(Quadtree *tree, int square, Box box, AvInts *found) {
  const int x_lo = box.v[0], y_lo = box.v[1], x_hi = box.v[2], y_hi = box.v[3];
  const Square *s = &tree->squares.items[square];
  const bool overlaps = s->x <= x_hi && x_lo < s->x + s->size && s->y <= y_hi && y_lo < s->y + s->size;
  if (!overlaps) {
    // Nothing in this square can be in the rectangle: skip it and everything under it.
    draw(tree, square, "rejected");
    AvInts skipped = {0};
    collect(tree, square, &skipped);
    if (skipped.len > 0) av_plane_mark_all(tree->plane, skipped.items, skipped.len, "rejected");
    return;
  }
  draw(tree, square, "active");
  for (int i = 0; i < s->points.len; i++) {
    const int p = s->points.items[i];
    tree->looked++;
    av_set(tree->t, "points tested", av_int(tree->looked));
    if (x_lo <= tree->xs[p] && tree->xs[p] <= x_hi && y_lo <= tree->ys[p] && tree->ys[p] <= y_hi) {
      av_push(found, p);
      av_plane_mark(tree->plane, p, "path");
      av_set(tree->t, "found", av_int(found->len));
    } else {
      av_plane_mark(tree->plane, p, "visited");
    }
  }
  for (int i = 0; i < s->children.len; i++) search_in(tree, s->children.items[i], box, found);
}

// Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included.
static AvInts search(Quadtree *tree, Box box) {
  AvInts found = {0};
  tree->looked = 0;
  search_in(tree, 0, box, &found);
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  const int size = (int)av_get_int(input, "size");
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(size));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(size));
  AvPlane *plane = av_plane(t, "plane", spec);
  const AvJson *input_points = av_get(input, "points");
  int n = av_len(input_points);
  int *xs = AV_NEW(int, n);
  int *ys = AV_NEW(int, n);
  for (int i = 0; i < n; i++) {
    xs[i] = (int)av_at_int(av_at(input_points, i), 0);
    ys[i] = (int)av_at_int(av_at(input_points, i), 1);
  }
  const int capacity = (int)av_get_int(input, "capacity");
  av_set(t, "capacity", av_int(capacity));
  Quadtree tree = {t, plane, xs, ys, capacity, {0}, 0, 0};
  new_square(&tree, 0, 0, size, 0);
  AvInts points = {0};
  for (int i = 0; i < n; i++) {
    const int p = av_plane_add_labelled(plane, xs[i], ys[i], name(i), "dot");
    av_push(&points, p);
    insert(&tree, p);
  }
  if (av_has(input, "range")) {
    const AvJson *range = av_get(input, "range");
    const Box box = {{(int)av_at_int(range, 0), (int)av_at_int(range, 1), (int)av_at_int(range, 2),
                      (int)av_at_int(range, 3)}};
    av_plane_mark_all(plane, points.items, points.len, "idle");
    double corners[] = {box.v[0], box.v[1], box.v[2], box.v[1], box.v[2], box.v[3], box.v[0], box.v[3]};
    av_plane_path(plane, "range", corners, 4, true, "target");
    search(&tree, box);
  }
}

ALGOVIZ_TOPIC("trees/quadtree", run);
