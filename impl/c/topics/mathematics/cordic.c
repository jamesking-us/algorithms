// CORDIC: compute the cosine and sine of an angle with nothing but shifts, additions and a small table.
//
// Rotate the vector (1, 0) towards the angle in steps of ±atan(2^−i), for i = 0, 1, 2, ... A rotation by
// atan(2^−i) multiplies by cos(atan(2^−i)) and adds 2^−i times the swapped vector; leave out the cosine
// factor and what remains is a shift and an add. Each step turns whichever way reduces the angle still
// to go. The steps skipped the same factor every time, so at the end the vector is too long by a known
// gain, 1/K ≈ 1.6468, and one multiplication by K puts it back on the unit circle.
//
// Numbers are fixed point, as in hardware: whole numbers in units of 2^−16.
#include <stdbool.h>

#include "algoviz/topic.h"

enum { BITS = 16 };
static const long long ONE = 1LL << BITS;  // 1.0 in fixed point
// atan(2^−i) in units of 2^−16 radians, for i = 0 .. 15: the table a CORDIC unit keeps in ROM.
static const long long ANGLES[] = {51472, 30386, 16055, 8150, 4091, 2047, 1024, 512, 256, 128, 64, 32, 16, 8, 4, 2};
static const long long QUARTER_TURN = 102944;  // π/2 in units of 2^−16
enum { ATAN, D, X, Y, LEFT };                  // the columns of the steps table

// The square root by Newton's iteration.
//
// Written out, with a fixed number of steps, so that all four languages of this site compute
// exactly the same digits. In your own code, call the library's sqrt.
static double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 60; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// K = the product of cos(atan(2^−i)) = 1/√(1 + 2^−2i) over the steps, in fixed point.
static long long gain(int steps) {
  double k = 1.0;
  double scale = 1.0;
  for (int i = 0; i < steps; i++) {
    k /= square_root(1.0 + scale * scale);
    scale /= 2.0;
  }
  return (long long)(k * (double)ONE + 0.5);
}

// A fixed-point number as a double.
static double real(long long value) { return (double)value / (double)ONE; }

// A fixed-point angle in radians, in degrees.
static double degrees(long long angle) { return real(angle) * 180.0 / AV_PI; }

// Put (cos, sin) of the fixed-point angle, in fixed point, in result. |angle| must be at most π.
//
// With prescale the vector starts at (K, 0) instead of (1, 0), as in hardware, and comes out the right
// length without the final multiplication.
static void cordic(long long angle, int steps, bool prescale, AvGrid *table, AvPlane *plane, AvPlot *chart,
                   AvTracer *t, long long result[2]) {
  const long long k = gain(steps);
  av_set(t, "K", av_real(real(k)));
  long long x = prescale ? k : ONE;
  long long y = 0;
  long long z = angle;  // the angle still to turn
  // The steps can turn at most about 99.9°: reach the rest of the circle with an exact quarter turn first.
  if (z > QUARTER_TURN) {
    const long long old_x = x;
    x = -y;
    y = old_x;
    z -= QUARTER_TURN;
    av_note(t, "More than 90° to go: turn a quarter first, which only swaps x and y");
  } else if (z < -QUARTER_TURN) {
    const long long old_x = x;
    x = y;
    y = -old_x;
    z += QUARTER_TURN;
    av_note(t, "More than 90° the other way: turn a quarter first, which only swaps x and y");
  }
  int tip = av_plane_add_labelled(plane, real(x), real(y), "start", "dot");
  av_plane_path(plane, "vector", ((double[]){0.0, 0.0, real(x), real(y)}), 2, false, "active");
  av_plot_add(chart, "angle left", 0, degrees(z));
  for (int i = 0; i < steps; i++) {
    const int d = z >= 0 ? 1 : -1;  // turn towards the target
    av_grid_set_real(table, i, ATAN, degrees(ANGLES[i]));
    av_grid_set(table, i, D, d);
    const long long next_x = x - d * (y >> i);  // rotate by d·atan(2^−i) and stretch by √(1 + 2^−2i)
    const long long next_y = y + d * (x >> i);
    x = next_x;
    y = next_y;
    z -= d * ANGLES[i];
    av_grid_set_real(table, i, X, real(x));
    av_grid_set_real(table, i, Y, real(y));
    av_grid_set_real(table, i, LEFT, degrees(z));
    av_plot_add(chart, "angle left", i + 1, degrees(z));
    av_plane_mark(plane, tip, "visited");
    tip = av_plane_add_labelled(plane, real(x), real(y), av_format("%d", i + 1), "dot");
    av_plane_path(plane, "vector", ((double[]){0.0, 0.0, real(x), real(y)}), 2, false, "active");
  }
  if (!prescale) {
    av_set(t, "length", av_real(square_root(real(x) * real(x) + real(y) * real(y))));
    x = (x * k) >> BITS;  // undo the stretching of all the steps at once
    y = (y * k) >> BITS;
    av_note(t, "Multiply by K to undo the stretch of every step: the vector returns to the unit circle");
  } else {
    av_note(t, "The vector started K long, so the stretch of the steps has brought it to the unit circle");
  }
  av_plane_mark(plane, tip, "visited");
  tip = av_plane_add_labelled(plane, real(x), real(y), "cos, sin", "diamond");
  av_plane_mark(plane, tip, "path");
  av_plane_path(plane, "vector", ((double[]){0.0, 0.0, real(x), real(y)}), 2, false, "path");
  av_set(t, "cos", av_real(real(x)));
  av_set(t, "sin", av_real(real(y)));
  result[0] = x;
  result[1] = y;
}

// Points around the circle of radius 1, where the answer lies, as x0, y0, x1, y1, ...
static double *unit_circle(int segments) {
  double *circle = AV_NEW(double, 2 * segments);
  for (int k = 0; k < segments; k++) {
    const double angle = 2.0 * AV_PI * k / segments;
    circle[2 * k] = av_cos(angle);
    circle[2 * k + 1] = av_sin(angle);
  }
  return circle;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Vector");
  av_legend(t, "path", "Result");
  const int steps = (int)av_get_int(input, "steps");
  const double radians = av_get_real(input, "degrees") * AV_PI / 180.0;
  const long long angle = radians >= 0 ? (long long)(radians * (double)ONE + 0.5)
                                       : -(long long)(-radians * (double)ONE + 0.5);
  av_set(t, "angle", av_real(av_get_real(input, "degrees")));
  AvPlane *plane = av_plane(t, "rotation", av_get(input, "plane"));
  av_plane_path(plane, "unit circle", unit_circle(48), 48, true, NULL);
  av_plane_path(plane, "target", ((double[]){0.0, 0.0, 1.2 * av_cos(radians), 1.2 * av_sin(radians)}), 2, false, NULL);
  const char **rows = AV_NEW(const char *, steps);
  for (int i = 0; i < steps; i++) {
    rows[i] = av_format("%d", i);
  }
  AvGrid *table =
      av_table(t, "steps", rows, steps, ((const char *[]){"atan 2^-i (°)", "d", "x", "y", "angle left (°)"}), 5);
  AvPlot *chart = av_plot(t, "angle", ((const char *[]){"angle left"}), 1, "step", "degrees");
  const bool prescale = av_has(input, "prescale") && av_get_bool(input, "prescale");
  long long result[2];
  cordic(angle, steps, prescale, table, plane, chart, t, result);
}

ALGOVIZ_TOPIC("mathematics/cordic", run);
