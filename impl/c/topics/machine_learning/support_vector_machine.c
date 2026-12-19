// Support vector machine: the line between two classes with the widest margin, found by sequential minimal optimisation.
#include <math.h>

#include "algoviz/topic.h"

static const double TOLERANCE = 0.001;  // stop when no pair of points breaks the optimality conditions by more than this

// Two points on the line w1·x + w2·y + b = level, on opposite edges of the plane, as x0, y0, x1, y1 in xy.
// Returns how many points: 0 if there is no line.
static int line(const AvPlane *plane, double w1, double w2, double b, double level, double xy[4]) {
  if (w1 == 0.0 && w2 == 0.0) return 0;
  if (fabs(w2) >= fabs(w1)) {  // closer to horizontal: one end on the left edge, one on the right
    xy[0] = av_plane_x_min(plane);
    xy[1] = (level - b - w1 * av_plane_x_min(plane)) / w2;
    xy[2] = av_plane_x_max(plane);
    xy[3] = (level - b - w1 * av_plane_x_max(plane)) / w2;
    return 2;
  }
  xy[0] = (level - b - w2 * av_plane_y_min(plane)) / w1;
  xy[1] = av_plane_y_min(plane);
  xy[2] = (level - b - w2 * av_plane_y_max(plane)) / w1;
  xy[3] = av_plane_y_max(plane);
  return 2;
}

// The maximal violating pair: i and j, and the b that each of them asks for.
typedef struct {
  int i, j;
  double high, low;
} Pair;

// A linear support vector machine trained in its dual form.
//
// Each point k has a class y_k of +1 or -1 and a multiplier alpha_k between 0 and C, and the
// multipliers always balance: Σ alpha_k·y_k = 0. The line is w·p + b = 0 with
// w = Σ alpha_k·y_k·p_k, so only points with alpha above zero, the support vectors, shape it.
typedef struct {
  AvPlane *plane;
  AvGrid *alphas;
  AvTracer *t;
  const int *points;
  const int *signs;
  int count;
  double c;
  double *alpha;
  double w1;
  double w2;
  double b;
  int *markers;  // the diamond over each support vector, or -1
} Machine;

// The kernel: here the plain dot product of two points.
static double dot(const Machine *m, int i, int j) {
  return av_plane_x(m->plane, m->points[i]) * av_plane_x(m->plane, m->points[j]) +
         av_plane_y(m->plane, m->points[i]) * av_plane_y(m->plane, m->points[j]);
}

// The b that would put point k exactly on its own margin line: y_k - w·p_k.
static double offset(const Machine *m, int k) {
  return m->signs[k] - (m->w1 * av_plane_x(m->plane, m->points[k]) + m->w2 * av_plane_y(m->plane, m->points[k]));
}

// w·p + b for point k: positive on the +1 side of the line.
static double score(const Machine *m, int k) {
  return m->w1 * av_plane_x(m->plane, m->points[k]) + m->w2 * av_plane_y(m->plane, m->points[k]) + m->b;
}

// Whether alpha_k·y_k may grow: alpha_k is below C for a +1 point, above 0 for a -1 point.
static bool can_raise(const Machine *m, int k) { return m->signs[k] > 0 ? m->alpha[k] < m->c : m->alpha[k] > 0.0; }

// Whether alpha_k·y_k may shrink.
static bool can_lower(const Machine *m, int k) { return m->signs[k] > 0 ? m->alpha[k] > 0.0 : m->alpha[k] < m->c; }

// The maximal violating pair: of the points free to move, i asks for the largest b and j for the smallest.
//
// At the optimum no point that may be raised asks for more than any point that may be
// lowered, and b sits between the two. i or j is -1 if there is none.
static Pair worst_pair(const Machine *m) {
  Pair worst = {-1, -1, 0.0, 0.0};
  for (int k = 0; k < m->count; k++) {
    const double value = offset(m, k);
    if (can_raise(m, k) && (worst.i < 0 || value > worst.high)) {
      worst.i = k;
      worst.high = value;
    }
    if (can_lower(m, k) && (worst.j < 0 || value < worst.low)) {
      worst.j = k;
      worst.low = value;
    }
  }
  return worst;
}

// Draw the line and the two margin lines, where the score is +1 and -1.
static void show(Machine *m) {
  double xy[4];
  int n = line(m->plane, m->w1, m->w2, m->b, 0.0, xy);
  av_plane_path(m->plane, "boundary", xy, n, false, "path");
  n = line(m->plane, m->w1, m->w2, m->b, 1.0, xy);
  av_plane_path(m->plane, "margin +1", xy, n, false, NULL);
  n = line(m->plane, m->w1, m->w2, m->b, -1.0, xy);
  av_plane_path(m->plane, "margin -1", xy, n, false, NULL);
}

// Put a diamond over point k while it is a support vector, and take it away when it stops being one.
static void mark_support(Machine *m, int k) {
  if (m->alpha[k] > 0.0 && m->markers[k] < 0) {
    m->markers[k] = av_plane_add_labelled(m->plane, av_plane_x(m->plane, m->points[k]),
                                          av_plane_y(m->plane, m->points[k]), NULL, "diamond");
    av_plane_group(m->plane, m->markers[k], (m->signs[k] + 1) / 2);
  } else if (m->alpha[k] == 0.0 && m->markers[k] >= 0) {
    av_plane_remove(m->plane, m->markers[k]);
    m->markers[k] = -1;
  }
}

// Move alpha_i and alpha_j together, keeping Σ alpha·y = 0, as far as helps and the limits 0 and C allow.
static void step(Machine *m, int i, int j, double high, double low) {
  // Along this direction w changes by d·(p_i - p_j), and the objective is a parabola in d.
  double curvature = dot(m, i, i) + dot(m, j, j) - 2.0 * dot(m, i, j);
  if (curvature <= 0.0) curvature = 1e-12;  // two points in the same place: the objective is a straight line, so go to a limit
  double d = (high - low) / curvature;
  const double room_i = m->signs[i] > 0 ? m->c - m->alpha[i] : m->alpha[i];
  const double room_j = m->signs[j] > 0 ? m->alpha[j] : m->c - m->alpha[j];
  if (room_i < d) d = room_i;
  if (room_j < d) d = room_j;

  m->alpha[i] = m->alpha[i] + m->signs[i] * d;
  m->alpha[j] = m->alpha[j] - m->signs[j] * d;
  if (d == room_i) m->alpha[i] = m->signs[i] > 0 ? m->c : 0.0;  // land exactly on the limit
  if (d == room_j) m->alpha[j] = m->signs[j] > 0 ? 0.0 : m->c;
  av_grid_set_real(m->alphas, 0, i, m->alpha[i]);
  av_grid_set_real(m->alphas, 0, j, m->alpha[j]);
  m->w1 += d * (av_plane_x(m->plane, m->points[i]) - av_plane_x(m->plane, m->points[j]));
  m->w2 += d * (av_plane_y(m->plane, m->points[i]) - av_plane_y(m->plane, m->points[j]));
}

// Improve the worst pair until no pair breaks the conditions by more than the tolerance. Whether that happened.
static bool train(Machine *m, int max_steps) {
  for (int steps = 0; steps <= max_steps; steps++) {
    const Pair worst = worst_pair(m);
    if (worst.i >= 0 && worst.j >= 0) m->b = (worst.high + worst.low) / 2.0;  // b halfway between what the two sides ask for
    if (steps > 0) show(m);
    if (worst.i < 0 || worst.j < 0 || worst.high - worst.low < TOLERANCE) return true;
    if (steps == max_steps) return false;
    av_set(m->t, "violation", av_real(worst.high - worst.low));
    av_plane_pair(m->plane, m->points[worst.i], m->points[worst.j]);
    step(m, worst.i, worst.j, worst.high, worst.low);
    mark_support(m, worst.i);
    mark_support(m, worst.j);
  }
  return false;
}

static int support_vectors(const Machine *m) {
  int count = 0;
  for (int k = 0; k < m->count; k++) {
    if (m->alpha[k] > 0.0) count++;
  }
  return count;
}

// Points on the wrong side of the line, or on it.
static int training_errors(const Machine *m) {
  int wrong = 0;
  for (int k = 0; k < m->count; k++) {
    if (m->signs[k] * score(m, k) <= 0.0) wrong++;
  }
  return wrong;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  const AvJson *items = av_get(input, "points");
  const int count = av_len(items);
  int *points = AV_NEW(int, count);
  int *signs = AV_NEW(int, count);
  const char **columns = AV_NEW(const char *, count);
  for (int k = 0; k < count; k++) {
    const AvJson *item = av_at(items, k);
    const int label = (int)av_at_int(item, 2);
    const int point =
        av_plane_add_labelled(plane, av_at_real(item, 0), av_at_real(item, 1), av_format("%d", k + 1), "dot");
    av_plane_group(plane, point, label);
    points[k] = point;
    signs[k] = label == 1 ? 1 : -1;
    columns[k] = av_format("%d", k + 1);
  }
  const char *rows[] = {"alpha"};
  AvGrid *alphas = av_table(t, "alpha", rows, 1, columns, count);
  av_set(t, "C", av_json(av_get(input, "c")));

  const int max_steps = (int)av_get_int(input, "max_steps");
  int *markers = AV_NEW(int, count);
  for (int k = 0; k < count; k++) markers[k] = -1;
  Machine machine = {plane, alphas, t, points, signs, count, av_get_real(input, "c"), AV_NEW(double, count),
                     0.0,   0.0,    0.0, markers};
  if (!train(&machine, max_steps)) {
    av_notef(t, "Stopped at the limit of %d steps: some pair still breaks the conditions", max_steps);
  }
  av_set(t, "violation", av_null());
  av_set(t, "support vectors", av_int(support_vectors(&machine)));
  av_set(t, "training errors", av_int(training_errors(&machine)));
}

ALGOVIZ_TOPIC("machine-learning/support-vector-machine", run);
