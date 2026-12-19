// RRT motion planning: grow a tree from the start through free space by repeatedly picking a random
// point, finding the tree node nearest to it and taking one short step from that node towards the point.
// A step that would cross an obstacle is thrown away. When a node lands near the goal, the route is read
// back through the parents.
#include "algoviz/topic.h"

typedef const double *Rectangle;  // x_min, y_min, x_max, y_max

// Newton's method, written out so that every language computes the same digits: start above the
// root and step down until the steps stop getting smaller.
static double square_root(double x) {
  if (x <= 0.0) {
    return 0.0;
  }
  double root = x > 1.0 ? x : 1.0;
  while (true) {
    const double closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

// One pair of opposite sides: narrow the interval of s for which a + s (b - a) lies between them.
// False if the interval becomes empty.
static bool clip(double start, double delta, double low, double high, double *enter, double *leave) {
  if (delta == 0.0) {
    return !(start < low || start > high);  // parallel to these sides: inside them or outside
  }
  double first = (low - start) / delta;
  double second = (high - start) / delta;
  if (first > second) {
    const double swap = first;
    first = second;
    second = swap;
  }
  if (first > *enter) {
    *enter = first;
  }
  if (second < *leave) {
    *leave = second;
  }
  return *enter <= *leave;
}

// Whether the segment from a to b touches a rectangle. The segment is a + s (b - a) for s from 0 to 1;
// each pair of opposite sides admits an interval of s, and the segment touches the rectangle exactly
// when the two intervals and [0, 1] have a point in common.
static bool crosses(double ax, double ay, double bx, double by, Rectangle box) {
  double enter = 0.0;
  double leave = 1.0;
  if (!clip(ax, bx - ax, box[0], box[2], &enter, &leave)) {
    return false;
  }
  return clip(ay, by - ay, box[1], box[3], &enter, &leave);
}

// A length rounded to one decimal place, for showing.
static double one_place(double value) { return (int)(value * 10.0 + 0.5) / 10.0; }

// The tree being grown: every node is a point with a parent, and the start is node 0.
typedef struct {
  AvPlane *plane;
  const Rectangle *obstacles;
  int obstacle_count;
  const double *goal;
  double step;
  double goal_radius;
  double goal_bias;
  AvPrng *prng;
  AvTracer *t;
  AvReals x;
  AvReals y;
  AvInts parent;
  int samples;
  int blocked;
  AvInts point;  // the plane's number for each node
  int goal_point;
  int probe;  // the plane's number for the sample being shown, once there is one
} Tree;

static Tree *new_tree(AvPlane *plane, const Rectangle *obstacles, int obstacle_count, const double *start,
                      const double *goal, double step, double goal_radius, double goal_bias, AvPrng *prng,
                      AvTracer *t) {
  Tree *tree = AV_NEW(Tree, 1);
  *tree = (Tree){plane, obstacles, obstacle_count, goal, step, goal_radius, goal_bias, prng, t, {0}, {0}, {0},
                 0, 0, {0}, -1, -1};
  av_push(&tree->x, start[0]);
  av_push(&tree->y, start[1]);
  av_push(&tree->parent, -1);
  for (int k = 0; k < obstacle_count; k++) {
    const Rectangle box = obstacles[k];
    const double corners[] = {box[0], box[1], box[2], box[1], box[2], box[3], box[0], box[3]};
    av_plane_path(plane, av_format("obstacle %d", k + 1), corners, 4, true, "visited");
  }
  av_push(&tree->point, av_plane_add_labelled(plane, start[0], start[1], "start", "dot"));
  av_plane_mark(plane, tree->point.items[0], "pivot");
  tree->goal_point = av_plane_add_labelled(plane, goal[0], goal[1], "goal", "dot");
  av_plane_mark(plane, tree->goal_point, "target");
  return tree;
}

// A random point of the plane, or, with probability `goal_bias`, the goal itself.
static void sample(Tree *tree, double *sx, double *sy) {
  const bool towards_goal = av_prng_next_double(tree->prng) < tree->goal_bias;
  if (towards_goal) {
    *sx = tree->goal[0];
    *sy = tree->goal[1];
    return;
  }
  const double u = av_prng_next_double(tree->prng);
  const double v = av_prng_next_double(tree->prng);
  const AvPlane *plane = tree->plane;
  *sx = av_plane_x_min(plane) + u * (av_plane_x_max(plane) - av_plane_x_min(plane));
  *sy = av_plane_y_min(plane) + v * (av_plane_y_max(plane) - av_plane_y_min(plane));
}

// The node closest to a point, by comparing squared distances; the earliest of equals.
static int nearest(const Tree *tree, double px, double py) {
  const double *x = tree->x.items;
  const double *y = tree->y.items;
  int best = 0;
  double best_distance = (x[0] - px) * (x[0] - px) + (y[0] - py) * (y[0] - py);
  for (int node = 1; node < tree->x.len; node++) {
    const double distance = (x[node] - px) * (x[node] - px) + (y[node] - py) * (y[node] - py);
    if (distance < best_distance) {
      best = node;
      best_distance = distance;
    }
  }
  return best;
}

// Whether the straight segment from a to b stays clear of every obstacle.
static bool is_free(const Tree *tree, double ax, double ay, double bx, double by) {
  for (int k = 0; k < tree->obstacle_count; k++) {
    if (crosses(ax, ay, bx, by, tree->obstacles[k])) {
      return false;
    }
  }
  return true;
}

// One round: sample, find the nearest node, step towards the sample. Returns the new node, or
// -1 if the step was blocked.
static int extend(Tree *tree, bool detailed) {
  AvPlane *plane = tree->plane;
  tree->samples++;
  double sx = 0.0;
  double sy = 0.0;
  sample(tree, &sx, &sy);
  const int near = nearest(tree, sx, sy);
  if (detailed) {
    if (tree->probe == -1) {
      tree->probe = av_plane_add_labelled(plane, sx, sy, "sample", "diamond");
      av_plane_mark(plane, tree->probe, "active");
    } else {
      av_plane_move(plane, tree->probe, sx, sy);
    }
    av_plane_pair(plane, tree->probe, tree->point.items[near]);
  }
  const double near_x = tree->x.items[near];
  const double near_y = tree->y.items[near];
  const double dx = sx - near_x;
  const double dy = sy - near_y;
  const double squared = dx * dx + dy * dy;
  if (squared == 0.0) {
    return -1;  // the sample is a node already
  }
  double nx = sx;
  double ny = sy;
  if (squared > tree->step * tree->step) {
    const double scale = tree->step / square_root(squared);
    nx = near_x + dx * scale;
    ny = near_y + dy * scale;
  }
  if (!is_free(tree, near_x, near_y, nx, ny)) {
    tree->blocked++;
    if (detailed) {
      av_plane_path(plane, "blocked", ((double[]){near_x, near_y, nx, ny}), 2, false, "frontier");
    }
    return -1;
  }
  av_push(&tree->x, nx);
  av_push(&tree->y, ny);
  av_push(&tree->parent, near);
  const int added = av_plane_add(plane, nx, ny);
  av_push(&tree->point, added);
  const int node = tree->x.len - 1;
  av_plane_path(plane, av_format("edge %d", node), ((double[]){near_x, near_y, nx, ny}), 2, false, "tree");
  return node;
}

static bool reached(const Tree *tree, int node) {
  const double dx = tree->x.items[node] - tree->goal[0];
  const double dy = tree->y.items[node] - tree->goal[1];
  return dx * dx + dy * dy <= tree->goal_radius * tree->goal_radius;
}

// Take the sample and the last blocked step off the picture.
static void hide_sample(Tree *tree) {
  if (tree->probe != -1) {
    av_plane_remove(tree->plane, tree->probe);
    tree->probe = -1;
    if (tree->blocked > 0) {
      av_plane_path(tree->plane, "blocked", NULL, 0, false, NULL);
    }
  }
}

// Extend the tree until a node is within reach of the goal. Returns that node, or -1 if the
// samples run out. The first `detail` rounds show the sample and the nearest node.
static int grow(Tree *tree, int max_samples, int detail) {
  for (int round = 0; round < max_samples; round++) {
    const bool detailed = tree->samples < detail;
    const int node = extend(tree, detailed);
    if (detailed) {
      av_set(tree->t, "samples", av_int(tree->samples));
    }
    if (node != -1 && reached(tree, node)) {
      return node;
    }
    if (detailed && tree->samples == detail) {
      hide_sample(tree);
      av_note(tree->t, "Every round is the same. From here on only the nodes that are added are shown");
    }
  }
  return -1;
}

// The nodes from the start to a node, read back through the parents.
static AvInts route(const Tree *tree, int node) {
  AvInts nodes = {0};
  while (node != -1) {
    av_push(&nodes, node);
    node = tree->parent.items[node];
  }
  for (int i = 0, j = nodes.len - 1; i < j; i++, j--) {
    const int swap = nodes.items[i];
    nodes.items[i] = nodes.items[j];
    nodes.items[j] = swap;
  }
  return nodes;
}

// Grow a tree for the input's map and return the route found (empty if there is none).
static AvInts plan(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Obstacle");
  av_legend(t, "tree", "Tree");
  av_legend(t, "pivot", "Start");
  av_legend(t, "target", "Goal");
  av_legend(t, "active", "Sample");
  av_legend(t, "frontier", "Blocked step");
  av_legend(t, "path", "Route");
  AvPlane *plane = av_plane(t, "space", av_get(input, "plane"));
  const AvJson *boxes = av_get(input, "obstacles");
  Rectangle *obstacles = AV_NEW(Rectangle, av_len(boxes));
  for (int k = 0; k < av_len(boxes); k++) {
    obstacles[k] = av_as_reals(av_at(boxes, k));
  }
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Tree *tree = new_tree(plane, obstacles, av_len(boxes), av_as_reals(av_get(input, "start")),
                        av_as_reals(av_get(input, "goal")), av_get_real(input, "step"),
                        av_get_real(input, "goal_radius"), av_get_real(input, "goal_bias"), &prng, t);
  const int last = grow(tree, (int)av_get_int(input, "max_samples"), (int)av_get_int(input, "detail"));
  hide_sample(tree);
  av_set(t, "samples", av_int(tree->samples));
  av_set(t, "nodes", av_int(tree->x.len));
  av_set(t, "blocked steps", av_int(tree->blocked));
  if (last == -1) {
    av_notef(t, "No node came within reach of the goal in %d samples: that is no proof that there is no route",
             tree->samples);
    return (AvInts){0};
  }
  const AvInts nodes = route(tree, last);
  double length = 0.0;
  double *line = AV_NEW(double, 2 * nodes.len);
  AvInts points = {0};
  for (int k = 0; k < nodes.len; k++) {
    const int node = nodes.items[k];
    line[2 * k] = tree->x.items[node];
    line[2 * k + 1] = tree->y.items[node];
    if (k > 0) {
      const int before = nodes.items[k - 1];
      const double dx = tree->x.items[node] - tree->x.items[before];
      const double dy = tree->y.items[node] - tree->y.items[before];
      length += square_root(dx * dx + dy * dy);
      av_push(&points, tree->point.items[node]);
    }
  }
  av_plane_path(plane, "route", line, nodes.len, false, "path");
  av_plane_mark_all(plane, points.items, points.len, "path");
  av_set(t, "route length", av_real(one_place(length)));
  av_notef(t, "A node is within reach of the goal after %d samples. Its parents lead back to the start: a route of %d "
              "steps",
           tree->samples, nodes.len - 1);
  return nodes;
}

static void run(const AvJson *input, AvTracer *t) { plan(input, t); }

ALGOVIZ_TOPIC("game-search/rrt-motion-planning", run);
