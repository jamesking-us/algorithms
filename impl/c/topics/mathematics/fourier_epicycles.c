// Fourier epicycles: redraw a closed outline with a chain of rotating circles.
//
// Read the outline's n points as complex numbers z = x + iy and take their discrete Fourier transform by
// the direct sum. Coefficient c_k is a circle: its size is the radius, its angle is where the radius
// starts, and k is how many times it turns while the outline is traced once (backwards for the upper half
// of the k). Joined tip to tail and all turning at once, the n circles pass through every point. Keeping
// only the largest few gives the closest outline that so few circles can draw.
#include "algoviz/topic.h"

static const double TAU = 6.283185307179586;
enum { ROWS = 8 };  // how many of the largest circles the table lists
enum { TURNS, RADIUS };  // its columns

// The square root by Newton's iteration, written out so that all four languages get the same digits.
//
// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
// sizes met here. In your own code, call the library's sqrt.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int i = 0; i < 60; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// A number that is not negative, to two decimal places.
static const char *two_places(double value) {
  const int hundredths = (int)(value * 100.0 + 0.5);
  return av_format("%d.%d%d", hundredths / 100, hundredths / 10 % 10, hundredths % 10);
}

// The transform of an outline, and the circles it stands for, largest first.
typedef struct {
  const double *xs;
  const double *ys;
  int n;
  double *re;
  double *im;
  int *order;  // n - 1 circles
} Epicycles;

// The squared radius of circle k.
static double size2(const Epicycles *e, int k) { return e->re[k] * e->re[k] + e->im[k] * e->im[k]; }

// How often circle k turns per trip round the outline: the upper half of the k turn backwards.
static int turns(const Epicycles *e, int k) { return k <= e->n / 2 ? k : k - e->n; }

// c_k = (1/n) * the sum over j of z_j * e^(-2 pi i k j / n), for every k.
static void transform(Epicycles *e) {
  const int n = e->n;
  for (int k = 0; k < n; k++) {
    double sum_re = 0.0;
    double sum_im = 0.0;
    for (int j = 0; j < n; j++) {
      const double angle = TAU * (k * j % n) / n;
      const double c = av_cos(angle);
      const double s = av_sin(angle);
      sum_re += e->xs[j] * c + e->ys[j] * s;  // (x + iy)(c - is)
      sum_im += e->ys[j] * c - e->xs[j] * s;
    }
    e->re[k] = sum_re / n;
    e->im[k] = sum_im / n;
  }
}

// A circle with its sort key: larger first, then the smaller k.
typedef struct {
  double size;
  int k;
} Sized;

static int compare_sized(const void *a, const void *b) {
  const Sized *x = a;
  const Sized *y = b;
  if (x->size != y->size) return x->size > y->size ? -1 : 1;
  return (x->k > y->k) - (x->k < y->k);
}

static Epicycles epicycles_new(const double *xs, const double *ys, int n) {
  Epicycles e = {xs, ys, n, AV_NEW(double, n), AV_NEW(double, n), AV_NEW(int, n)};
  transform(&e);
  // The circles in order of size. Coefficient 0 does not turn: it is the centre everything hangs from.
  Sized *sized = AV_NEW(Sized, n);
  for (int k = 1; k < n; k++) sized[k - 1] = (Sized){size2(&e, k), k};
  av_sort(sized, n - 1, sizeof sized[0], compare_sized);
  for (int i = 0; i < n - 1; i++) e.order[i] = sized[i].k;
  return e;
}

// The joints of the chain of the largest `circles` circles, `step` of `steps` of the way round:
// the centre, then the end of each radius in turn, as x0, y0, x1, y1, ... The last joint is the pen.
// Returns the number of joints.
static int chain(const Epicycles *e, int circles, int step, int steps, AvReals *joints) {
  joints->len = 0;
  double x = e->re[0];
  double y = e->im[0];
  av_push(joints, x);
  av_push(joints, y);
  const int count = circles < e->n - 1 ? circles : e->n - 1;
  for (int i = 0; i < count; i++) {
    const int k = e->order[i];
    const int turning = turns(e, k);
    const int forward = turning >= 0 ? turning : -turning;
    const double angle = TAU * (forward * step % steps) / steps;
    const double c = av_cos(angle);
    const double sine = av_sin(angle);
    const double s = turning >= 0 ? sine : -sine;
    x += e->re[k] * c - e->im[k] * s;  // (re + i im)(c + is)
    y += e->re[k] * s + e->im[k] * c;
    av_push(joints, x);
    av_push(joints, y);
  }
  return joints->len / 2;
}

// The root-mean-square distance from the outline's points to where the pen is at their moments.
static double error_of(const Epicycles *e, int circles) {
  double total = 0.0;
  AvReals joints = {0};
  for (int j = 0; j < e->n; j++) {
    chain(e, circles, j, e->n, &joints);
    const double pen_x = joints.items[joints.len - 2];
    const double pen_y = joints.items[joints.len - 1];
    total += (pen_x - e->xs[j]) * (pen_x - e->xs[j]) + (pen_y - e->ys[j]) * (pen_y - e->ys[j]);
  }
  return square_root(total / e->n);
}

// How far (x, y) lies outside the smallest upright box round the outline; 0 if it is inside.
static double outside(const double *xs, const double *ys, int n, double x, double y) {
  double x_min = xs[0], x_max = xs[0], y_min = ys[0], y_max = ys[0];
  for (int i = 1; i < n; i++) {
    if (xs[i] < x_min) x_min = xs[i];
    if (xs[i] > x_max) x_max = xs[i];
    if (ys[i] < y_min) y_min = ys[i];
    if (ys[i] > y_max) y_max = ys[i];
  }
  const double gaps[4] = {x_min - x, x - x_max, y_min - y, y - y_max};
  double over = 0.0;
  for (int i = 0; i < 4; i++) {
    if (gaps[i] > over) over = gaps[i];
  }
  return over;
}

// Turn the chain once, drawing it every few steps and the pen's path at every step.
// Returns how far the pen strays outside the outline's box.
static double draw(const Epicycles *e, int circles, int steps, int arm_every, AvPlane *plane) {
  av_plane_path(plane, "pen", NULL, 0, false, "path");
  double strayed = 0.0;
  AvReals joints = {0};
  for (int step = 0; step <= steps; step++) {
    const int count = chain(e, circles, step % steps, steps, &joints);
    if (step % arm_every == 0) {
      av_plane_path(plane, "chain", joints.items, count, false, "active");
    }
    const double x = joints.items[joints.len - 2];
    const double y = joints.items[joints.len - 1];
    av_plane_extend(plane, "pen", x, y);
    const double over = outside(e->xs, e->ys, e->n, x, y);
    if (over > strayed) strayed = over;
  }
  return strayed;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Chain of radii");
  av_legend(t, "path", "Path of the pen");
  av_legend(t, "done", "Circle in use");
  const AvJson *points = av_get(input, "points");
  const int count = av_len(points);
  double *xs = AV_NEW(double, count);
  double *ys = AV_NEW(double, count);
  double *outline = AV_NEW(double, 2 * count);
  for (int i = 0; i < count; i++) {
    xs[i] = av_at_real(av_at(points, i), 0);
    ys[i] = av_at_real(av_at(points, i), 1);
    outline[2 * i] = xs[i];
    outline[2 * i + 1] = ys[i];
  }
  AvPlane *plane = av_plane(t, "drawing", av_get(input, "plane"));
  av_plane_path(plane, "outline", outline, count, true, NULL);
  const Epicycles epicycles = epicycles_new(xs, ys, count);
  const int rows = ROWS < count - 1 ? ROWS : count - 1;
  const char **names = AV_NEW(const char *, rows);
  for (int i = 0; i < rows; i++) names[i] = av_format("%d", i + 1);
  AvGrid *table = av_table(t, "circles", names, rows, ((const char *[]){"turns", "radius"}), 2);
  AvPlot *chart = av_plot(t, "error", ((const char *[]){"rms error"}), 1, "circles", "distance");
  av_set(t, "points", av_int(count));
  for (int i = 0; i < rows; i++) {
    const int k = epicycles.order[i];
    av_grid_set(table, i, TURNS, turns(&epicycles, k));
    const double radius = square_root(size2(&epicycles, k));
    av_grid_set_real(table, i, RADIUS, (int)(radius * 100.0 + 0.5) / 100.0);  // to two places
  }
  av_plot_add(chart, "rms error", 0, error_of(&epicycles, 0));
  const int steps = (int)av_get_int(input, "steps");
  const int arm_every = (int)av_get_int(input, "arm_every");
  int used = 0;
  const AvJson *list = av_get(input, "circles");
  for (int c = 0; c < av_len(list); c++) {
    const int circles = (int)av_at_int(list, c);
    av_set(t, "circles", av_int(circles));
    const int shown = circles < rows ? circles : rows;
    for (int i = used; i < shown; i++) {
      av_grid_mark(table, i, TURNS, "done");
    }
    for (int i = shown; i < used; i++) {
      av_grid_mark(table, i, TURNS, "idle");
    }
    used = shown;
    const double strayed = draw(&epicycles, circles, steps, arm_every, plane);
    av_plot_add(chart, "rms error", circles, error_of(&epicycles, circles));
    av_set(t, "furthest outside the outline's box", av_str(two_places(strayed)));
  }
}

ALGOVIZ_TOPIC("mathematics/fourier-epicycles", run);
