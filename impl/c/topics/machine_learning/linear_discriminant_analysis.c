// Linear discriminant analysis: the direction that best separates two classes, and a threshold on it.
//
// Fisher's idea: project the points onto a line so that the two class means land far apart while each class
// stays tightly packed. That direction is w = S_w^-1 (mean B - mean A), where S_w, the within-class scatter,
// adds up how each class spreads around its own mean. A point is put in class B when its projection lies past
// the midpoint of the two projected means. Principal component analysis, which ignores the classes, is drawn
// for comparison: it follows the spread of all the points, which need not separate them at all.
#include "algoviz/topic.h"

static const char *const NAMES[] = {"A", "B"};

typedef struct {
  double x;
  double y;
} Vector;

// The symmetric scatter matrix [[xx, xy], [xy, yy]], as its three different entries.
typedef struct {
  double xx;
  double xy;
  double yy;
} Scatter;

// The mean of the points of class k.
static Vector class_mean(const AvPlane *plane, const AvInts *points, const AvInts *labels, int k) {
  double sum_x = 0.0;
  double sum_y = 0.0;
  int count = 0;
  for (int i = 0; i < points->len; i++) {
    if (labels->items[i] == k) {
      sum_x += av_plane_x(plane, points->items[i]);
      sum_y += av_plane_y(plane, points->items[i]);
      count++;
    }
  }
  return (Vector){sum_x / count, sum_y / count};
}

// S_w: for every point, the outer product of its offset from its own class mean, summed.
static Scatter within_scatter(const AvPlane *plane, AvGrid *scatter, const AvInts *points, const AvInts *labels,
                              const Vector *means) {
  double xx = 0.0;
  double xy = 0.0;
  double yy = 0.0;
  for (int i = 0; i < points->len; i++) {
    const Vector *mean = &means[labels->items[i]];
    const double dx = av_plane_x(plane, points->items[i]) - mean->x;
    const double dy = av_plane_y(plane, points->items[i]) - mean->y;
    xx += dx * dx;
    xy += dx * dy;
    yy += dy * dy;
  }
  av_grid_set_real(scatter, 0, 0, xx);
  av_grid_set_real(scatter, 0, 1, xy);
  av_grid_set_real(scatter, 1, 0, xy);
  av_grid_set_real(scatter, 1, 1, yy);
  return (Scatter){xx, xy, yy};
}

// w = S_w^-1 d for the difference d of the means, scaled to length 1.
//
// The inverse of [[a, b], [b, c]] is [[c, -b], [-b, a]] / (a c - b^2). If S_w cannot be inverted (every
// class lies on a line), the difference of the means itself is used.
static Vector fisher_direction(Scatter s, double dx, double dy) {
  const double det = s.xx * s.yy - s.xy * s.xy;
  double wx = dx;
  double wy = dy;
  if (det > 0.0) {
    wx = (s.yy * dx - s.xy * dy) / det;
    wy = (s.xx * dy - s.xy * dx) / det;
  }
  const double length = sqrt(wx * wx + wy * wy);
  if (length == 0.0) return (Vector){1.0, 0.0};
  return (Vector){wx / length, wy / length};
}

// The direction of greatest spread of all the points together, ignoring the classes.
//
// For the covariance [[a, b], [b, c]] the largest eigenvalue is m + sqrt(((a - c) / 2)^2 + b^2) with
// m = (a + c) / 2, and (b, lambda - a) or (lambda - c, b) points along it.
static Vector principal_direction(const AvPlane *plane, const AvInts *points) {
  double sum_x = 0.0;
  double sum_y = 0.0;
  for (int k = 0; k < points->len; k++) {
    sum_x += av_plane_x(plane, points->items[k]);
    sum_y += av_plane_y(plane, points->items[k]);
  }
  const double mean_x = sum_x / (double)points->len;
  const double mean_y = sum_y / (double)points->len;
  double a = 0.0;
  double b = 0.0;
  double c = 0.0;
  for (int k = 0; k < points->len; k++) {
    const double dx = av_plane_x(plane, points->items[k]) - mean_x;
    const double dy = av_plane_y(plane, points->items[k]) - mean_y;
    a += dx * dx;
    b += dx * dy;
    c += dy * dy;
  }
  const double half = (a - c) / 2.0;
  const double largest = (a + c) / 2.0 + sqrt(half * half + b * b);
  const Vector v = a >= c ? (Vector){largest - c, b} : (Vector){b, largest - a};
  const double length = sqrt(v.x * v.x + v.y * v.y);
  if (length == 0.0) return (Vector){1.0, 0.0};
  return (Vector){v.x / length, v.y / length};
}

// Two ends of the line through c along v, far enough apart to cross the whole plane, as x0, y0, x1, y1.
static const double *line_along(const AvPlane *plane, Vector c, Vector v) {
  const double reach = (av_plane_x_max(plane) - av_plane_x_min(plane)) + (av_plane_y_max(plane) - av_plane_y_min(plane));
  double *ends = AV_NEW(double, 4);
  ends[0] = c.x - reach * v.x;
  ends[1] = c.y - reach * v.y;
  ends[2] = c.x + reach * v.x;
  ends[3] = c.y + reach * v.y;
  return ends;
}

// Put each point in class B when its projection lies past the midpoint of the projected means.
// Returns the points that land in the wrong class.
static AvInts misclassified(const AvPlane *plane, const AvInts *points, const AvInts *labels, const Vector *means,
                            Vector v) {
  const double threshold = ((means[0].x + means[1].x) / 2.0) * v.x + ((means[0].y + means[1].y) / 2.0) * v.y;
  const bool b_high = (means[1].x - means[0].x) * v.x + (means[1].y - means[0].y) * v.y >= 0.0;  // which side is B?
  AvInts wrong = {0};
  for (int i = 0; i < points->len; i++) {
    const double along = av_plane_x(plane, points->items[i]) * v.x + av_plane_y(plane, points->items[i]) * v.y;
    const int guess = (along > threshold) == b_high ? 1 : 0;
    if (guess != labels->items[i]) av_push(&wrong, points->items[i]);
  }
  return wrong;
}

// Move every point to the nearest point of the line through c along v: one number instead of two.
static void project(AvPlane *plane, const AvInts *points, Vector c, Vector v) {
  for (int k = 0; k < points->len; k++) {
    const int p = points->items[k];
    const double along = (av_plane_x(plane, p) - c.x) * v.x + (av_plane_y(plane, p) - c.y) * v.y;
    av_plane_move(plane, p, c.x + along * v.x, c.y + along * v.y);
  }
}

// Find the discriminant direction and its decision boundary, compare it with PCA's, and project onto it.
static Vector lda(AvPlane *plane, AvGrid *scatter, AvTracer *t, const AvInts *points, const AvInts *labels) {
  const Vector means[2] = {class_mean(plane, points, labels, 0), class_mean(plane, points, labels, 1)};
  for (int k = 0; k < 2; k++) {
    const int centre = av_plane_add_labelled(plane, means[k].x, means[k].y, av_format("mean %s", NAMES[k]), "diamond");
    av_plane_group(plane, centre, k);
  }
  const Scatter s = within_scatter(plane, scatter, points, labels, means);

  const Vector w = fisher_direction(s, means[1].x - means[0].x, means[1].y - means[0].y);
  const Vector mid = {(means[0].x + means[1].x) / 2.0, (means[0].y + means[1].y) / 2.0};
  av_plane_path(plane, "LDA direction", line_along(plane, mid, w), 2, false, "path");
  av_set(t, "threshold", av_real(mid.x * w.x + mid.y * w.y));
  // The boundary is the line through the midpoint at right angles to w: one side is A, the other B.
  av_plane_path(plane, "boundary", line_along(plane, mid, (Vector){-w.y, w.x}), 2, false, "done");
  const AvInts wrong = misclassified(plane, points, labels, means, w);
  if (wrong.len > 0) av_plane_mark_all(plane, wrong.items, wrong.len, "rejected");
  av_set(t, "errors along LDA", av_int(wrong.len));

  const Vector p = principal_direction(plane, points);
  av_plane_path(plane, "PCA direction", line_along(plane, mid, p), 2, false, "visited");
  av_set(t, "errors along PCA", av_int(misclassified(plane, points, labels, means, p).len));

  project(plane, points, mid, w);
  return w;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "path", "LDA direction");
  av_legend(t, "done", "Boundary");
  av_legend(t, "visited", "PCA direction");
  av_legend(t, "rejected", "Misclassified");
  AvPlane *plane = av_plane(t, "data", av_get(input, "plane"));
  AvInts points = {0};
  AvInts labels = {0};
  const AvJson *classes = av_get(input, "classes");
  for (int k = 0; k < 2; k++) {
    const AvJson *items = av_at(classes, k);
    for (int i = 0; i < av_len(items); i++) {
      const AvJson *item = av_at(items, i);
      const int p = av_plane_add(plane, av_at_real(item, 0), av_at_real(item, 1));
      av_plane_group(plane, p, k);
      av_push(&points, p);
      av_push(&labels, k);
    }
  }
  const char *xy[] = {"x", "y"};
  AvGrid *scatter = av_table(t, "within-class scatter", xy, 2, xy, 2);
  lda(plane, scatter, t, &points, &labels);
}

ALGOVIZ_TOPIC("machine-learning/linear-discriminant-analysis", run);
