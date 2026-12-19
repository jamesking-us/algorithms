// Ray tracing with a bounding-volume hierarchy, in two dimensions.
//
// A ray is cast from the eye through each point of a screen, and the question is always the same: which
// shape does it hit first? Testing every shape for every ray is too slow. The hierarchy wraps the shapes
// in boxes, and boxes in bigger boxes: a ray that misses a box cannot hit anything inside it, so one
// cheap test rules out the whole subtree. The shapes here are circles and the boxes are upright
// rectangles.
#include <string.h>

#include "algoviz/topic.h"

#define TAU 6.283185307179586
enum { SIDES = 16 };      // a circle is drawn as a polygon of this many sides
#define FAR_AWAY 1.0e30  // further than any ray travels

typedef struct {
  double v[4];  // x0, y0, x1, y1
} Box;

typedef struct {
  double v[3];  // centre x, centre y, radius
} Circle;

static double min2(double a, double b) { return b < a ? b : a; }
static double max2(double a, double b) { return a < b ? b : a; }

// The square root by Newton's iteration, written out so that all four languages get the same digits.
// In your own code, call the library's sqrt.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int i = 0; i < 60; i++) root = (root + value / root) / 2.0;
  return root;
}

// How far along the ray from (ox, oy) in direction (dx, dy) it enters the box, in units of the direction's
// length; -1 if it misses. The slab test: the ray is inside the box while it is between the two vertical
// sides and between the two horizontal sides at once.
static double enters_box(const Box *box, double ox, double oy, double dx, double dy) {
  double near = 0.0;
  double far = FAR_AWAY;
  for (int axis = 0; axis < 2; axis++) {
    const double low = box->v[axis];
    const double high = box->v[axis + 2];
    const double o = axis == 0 ? ox : oy;
    const double d = axis == 0 ? dx : dy;
    if (d == 0.0) {
      if (o < low || o > high) return -1.0;
    } else {
      double first = (low - o) / d;
      double second = (high - o) / d;
      if (first > second) {
        const double swap = first;
        first = second;
        second = swap;
      }
      if (first > near) near = first;
      if (second < far) far = second;
    }
    if (near > far) return -1.0;
  }
  return near;
}

// How far along the ray it first meets the circle; -1 if it never does. The points of the ray at
// distance t are on the circle where a quadratic in t is zero.
static double hits_circle(const Circle *circle, double ox, double oy, double dx, double dy) {
  const double fx = ox - circle->v[0];
  const double fy = oy - circle->v[1];
  const double a = dx * dx + dy * dy;
  const double b = 2.0 * (fx * dx + fy * dy);
  const double c = fx * fx + fy * fy - circle->v[2] * circle->v[2];
  const double discriminant = b * b - 4.0 * a * c;
  if (discriminant < 0.0) return -1.0;
  const double root = square_root(discriminant);
  double t = (-b - root) / (2.0 * a);
  if (t < 0.0) t = (-b + root) / (2.0 * a);  // the eye is inside the circle
  return t >= 0.0 ? t : -1.0;
}

// How far along the ray it leaves the picture, for drawing a ray that hits nothing.
static double leaves_at(const Box *world, double ox, double oy, double dx, double dy) {
  double far = FAR_AWAY;
  for (int axis = 0; axis < 2; axis++) {
    const double low = world->v[axis];
    const double high = world->v[axis + 2];
    const double o = axis == 0 ? ox : oy;
    const double d = axis == 0 ? dx : dy;
    if (d != 0.0) {
      const double first = (low - o) / d;
      double second = (high - o) / d;
      if (first > second) second = first;
      if (second < far) far = second;
    }
  }
  return far < FAR_AWAY ? far : 0.0;
}

typedef AV_VEC(Box) Boxes;
typedef AV_VEC(AvNode *) NodeList;

// A binary tree of boxes over the circles. Every leaf holds one circle.
typedef struct {
  const Circle *circles;
  const char *split;
  AvPlane *plane;
  AvTracer *t;
  AvNodes *nodes;
  Boxes box;     // by node number
  AvInts leaf;   // the circle in a leaf; -1 for an inner node
  AvNode *root;
  int box_tests;
  int circle_tests;
  int depth;  // boxes on the longest way down
} Hierarchy;

// The smallest upright box round the given circles.
static Box bounds(const Hierarchy *h, const int *members, int count) {
  Box box = {{FAR_AWAY, FAR_AWAY, -FAR_AWAY, -FAR_AWAY}};
  for (int k = 0; k < count; k++) {
    const Circle *c = &h->circles[members[k]];
    box = (Box){{min2(box.v[0], c->v[0] - c->v[2]), min2(box.v[1], c->v[1] - c->v[2]), max2(box.v[2], c->v[0] + c->v[2]),
                 max2(box.v[3], c->v[1] + c->v[2])}};
  }
  return box;
}

static void draw_box(Hierarchy *h, const AvNode *node, const char *state) {
  const Box b = h->box.items[av_node_id(node)];
  av_plane_path(h->plane, av_format("box %d", av_node_id(node)),
                ((double[]){b.v[0], b.v[1], b.v[2], b.v[1], b.v[2], b.v[3], b.v[0], b.v[3]}), 4, true, state);
}

// The circles and the axis the sort compares on, for the comparator.
static const Circle *sort_circles;
static int sort_axis;

static int by_axis(const void *a, const void *b) {
  const int p = *(const int *)a;
  const int q = *(const int *)b;
  const double at_p = sort_circles[p].v[sort_axis];
  const double at_q = sort_circles[q].v[sort_axis];
  if (at_p != at_q) return at_p < at_q ? -1 : 1;
  return (p > q) - (p < q);
}

// Box the given circles, then split them in two along the axis their centres spread furthest on.
static AvNode *build(Hierarchy *h, const int *members, int count, int level) {
  if (level > h->depth) h->depth = level;
  AvNode *node = NULL;
  if (count == 1) {
    node = av_nodes_create_label(h->nodes, members[0], av_format("c%d", members[0]));
  } else {
    node = av_nodes_create_label(h->nodes, count, av_format("%d", count));
  }
  av_push(&h->box, bounds(h, members, count));
  av_push(&h->leaf, count == 1 ? members[0] : -1);
  draw_box(h, node, "frontier");
  if (count > 1) {
    double x_low = FAR_AWAY, x_high = -FAR_AWAY, y_low = FAR_AWAY, y_high = -FAR_AWAY;
    for (int k = 0; k < count; k++) {
      const Circle *c = &h->circles[members[k]];
      x_low = min2(x_low, c->v[0]);
      x_high = max2(x_high, c->v[0]);
      y_low = min2(y_low, c->v[1]);
      y_high = max2(y_high, c->v[1]);
    }
    const int axis = x_high - x_low >= y_high - y_low ? 0 : 1;
    int *ordered = AV_NEW(int, count);
    memcpy(ordered, members, sizeof(int) * (size_t)count);
    sort_circles = h->circles;
    sort_axis = axis;
    av_sort(ordered, count, sizeof(int), by_axis);
    int cut = count / 2;                       // the median: half the circles on each side
    if (strcmp(h->split, "midpoint") == 0) {  // cut space in half instead, whatever that does to the counts
      const double low = h->circles[ordered[0]].v[axis];
      const double high = h->circles[ordered[count - 1]].v[axis];
      const double middle = (low + high) / 2.0;
      int below = 0;
      for (int k = 0; k < count; k++) {
        if (h->circles[ordered[k]].v[axis] < middle) below++;
      }
      if (below > 0 && below < count) cut = below;
    }
    AvNode *left = build(h, ordered, cut, level + 1);
    AvNode *right = build(h, ordered + cut, count - cut, level + 1);
    av_node_set_children(node, ((AvNode *[]){left, right}), 2);
  }
  return node;
}

// How far along the ray's direction the centre of the node's box lies.
static double along(const Hierarchy *h, const AvNode *node, double ox, double oy, double dx, double dy) {
  const Box *b = &h->box.items[av_node_id(node)];
  return ((b->v[0] + b->v[2]) / 2.0 - ox) * dx + ((b->v[1] + b->v[3]) / 2.0 - oy) * dy;
}

static void hierarchy_init(Hierarchy *h, const Circle *circles, int count, const char *split, AvPlane *plane,
                           AvTracer *t) {
  *h = (Hierarchy){.circles = circles, .split = split, .plane = plane, .t = t};
  h->nodes = av_nodes(t, "hierarchy", "tree");
  int *all = AV_NEW(int, count);
  for (int i = 0; i < count; i++) all[i] = i;
  h->root = build(h, all, count, 1);
}

// The first circle the ray hits and how far along, or (-1, -1). With `follow`, every test is shown.
static int trace(Hierarchy *h, double ox, double oy, double dx, double dy, bool follow, double *best_t_out) {
  int best = -1;
  double best_t = -1.0;
  NodeList stack = {0};
  av_push(&stack, h->root);
  NodeList marked = {0};
  bool told = false;
  while (stack.len > 0) {
    AvNode *node = av_pop(&stack);
    h->box_tests++;
    const double entry = enters_box(&h->box.items[av_node_id(node)], ox, oy, dx, dy);
    const bool skip = entry < 0.0 || (best >= 0 && entry > best_t);
    if (follow) {
      av_push(&marked, node);
      av_nodes_pointer(h->nodes, "testing", node);
      if (skip) {
        av_node_mark(node, "target");
        draw_box(h, node, "target");
        if (entry >= 0.0 && !told) {
          told = true;
          av_notef(h->t, "The ray enters this box only after its hit on circle %d: nothing inside can be nearer", best);
        }
      } else {
        av_node_mark(node, "visited");
        draw_box(h, node, "visited");
      }
    }
    if (skip) continue;
    const int circle = h->leaf.items[av_node_id(node)];
    if (circle >= 0) {
      h->circle_tests++;
      const double hit = hits_circle(&h->circles[circle], ox, oy, dx, dy);
      if (hit >= 0.0 && (best < 0 || hit < best_t)) {
        best = circle;
        best_t = hit;
        if (follow) av_node_mark(node, "done");
      }
      continue;
    }
    AvNode *left = av_node_child_at(node, 0);
    AvNode *right = av_node_child_at(node, 1);
    // Look first in the child whose box centre is nearer along the ray: a hit there may rule the other out.
    if (along(h, left, ox, oy, dx, dy) <= along(h, right, ox, oy, dx, dy)) {
      av_push(&stack, right);
      av_push(&stack, left);
    } else {
      av_push(&stack, left);
      av_push(&stack, right);
    }
  }
  if (follow) {
    av_nodes_drop(h->nodes, "testing");
    av_set(h->t, "boxes tested for the followed ray", av_int(marked.len));
    for (int k = 0; k < marked.len; k++) {
      av_node_mark(marked.items[k], "idle");
      draw_box(h, marked.items[k], "frontier");
    }
  }
  *best_t_out = best_t;
  return best;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Bounding box");
  av_legend(t, "visited", "Box the ray enters");
  av_legend(t, "target", "Box ruled out: subtree skipped");
  av_legend(t, "done", "Circle hit");
  av_legend(t, "path", "Ray");
  const AvJson *given = av_get(input, "circles");
  const int count = av_len(given);
  Circle *circles = AV_NEW(Circle, count);
  for (int i = 0; i < count; i++) {
    const AvJson *circle = av_at(given, i);
    circles[i] = (Circle){{av_at_real(circle, 0), av_at_real(circle, 1), av_at_real(circle, 2)}};
  }
  AvPlane *plane = av_plane(t, "scene", av_get(input, "plane"));
  for (int i = 0; i < count; i++) {
    const Circle *c = &circles[i];
    double outline[2 * SIDES];
    for (int k = 0; k < SIDES; k++) {
      outline[2 * k] = c->v[0] + c->v[2] * av_cos(TAU * k / SIDES);
      outline[2 * k + 1] = c->v[1] + c->v[2] * av_sin(TAU * k / SIDES);
    }
    av_plane_path(plane, av_format("circle %d", i), outline, SIDES, true, NULL);
  }
  const double ox = av_at_real(av_get(input, "eye"), 0);
  const double oy = av_at_real(av_get(input, "eye"), 1);
  av_plane_add_labelled(plane, ox, oy, "eye", "diamond");
  const AvJson *screen = av_get(input, "screen");
  const double sx0 = av_at_real(av_at(screen, 0), 0);
  const double sy0 = av_at_real(av_at(screen, 0), 1);
  const double sx1 = av_at_real(av_at(screen, 1), 0);
  const double sy1 = av_at_real(av_at(screen, 1), 1);
  av_plane_path(plane, "screen", ((double[]){sx0, sy0, sx1, sy1}), 2, false, NULL);
  Hierarchy hierarchy;
  hierarchy_init(&hierarchy, circles, count, av_get_str(input, "split"), plane, t);
  av_set(t, "depth of the tree", av_int(hierarchy.depth));
  const int rays = (int)av_get_int(input, "rays");
  const AvJson *spec = av_get(input, "plane");
  const Box world = {{av_get_real(spec, "x_min"), av_get_real(spec, "y_min"), av_get_real(spec, "x_max"),
                      av_get_real(spec, "y_max")}};
  const char *series[] = {"with the hierarchy", "one by one"};
  AvPlot *chart = av_plot(t, "tests", series, 2, "ray", "tests");
  const int followed = (int)av_get_int(input, "follow");
  if (followed >= 0) {
    const double dx = sx0 + (sx1 - sx0) * followed / (rays - 1) - ox;
    const double dy = sy0 + (sy1 - sy0) * followed / (rays - 1) - oy;
    av_notef(t, "Follow ray %d down the tree: test a box, and go inside only if the ray enters it", followed);
    const double reach = leaves_at(&world, ox, oy, dx, dy);
    av_plane_path(plane, av_format("ray %d", followed), ((double[]){ox, oy, ox + dx * reach, oy + dy * reach}), 2, false,
                  "path");
    double ignored;
    trace(&hierarchy, ox, oy, dx, dy, true, &ignored);
    hierarchy.box_tests = 0;  // this ray is traced again in its turn
    hierarchy.circle_tests = 0;
  }
  for (int ray = 0; ray < rays; ray++) {  // one ray through each point of the screen
    const double dx = sx0 + (sx1 - sx0) * ray / (rays - 1) - ox;
    const double dy = sy0 + (sy1 - sy0) * ray / (rays - 1) - oy;
    const int before = hierarchy.box_tests + hierarchy.circle_tests;
    double found_t;
    const int found = trace(&hierarchy, ox, oy, dx, dy, false, &found_t);
    const double reach = found >= 0 ? found_t : leaves_at(&world, ox, oy, dx, dy);
    av_plane_path(plane, av_format("ray %d", ray), ((double[]){ox, oy, ox + dx * reach, oy + dy * reach}), 2, false,
                  "path");
    if (found >= 0) av_plane_add(plane, ox + dx * reach, oy + dy * reach);
    av_plot_add(chart, "with the hierarchy", ray, hierarchy.box_tests + hierarchy.circle_tests - before);
    av_plot_add(chart, "one by one", ray, count);
    av_set(t, "box tests", av_int(hierarchy.box_tests));
    av_set(t, "circle tests", av_int(hierarchy.circle_tests));
    av_set(t, "one by one would test", av_int((ray + 1) * count));
  }
}

ALGOVIZ_TOPIC("geometry/ray-tracing-bvh", run);
