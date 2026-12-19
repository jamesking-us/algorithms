// Perlin noise: smooth random-looking values from random gradients fixed at the points of a lattice.
//
// Each lattice point gets a random gradient: a slope in one dimension, a unit vector in two. The
// noise at a point between lattice points blends what the gradients of the surrounding lattice
// points predict for it, weighting them with the fade curve 6u^5 - 15u^4 + 10u^3, which is flat at
// both ends so that the pieces join without kinks. The noise is 0 at every lattice point. Adding
// octaves, copies at double the frequency and half the amplitude, gives finer detail.
#include "algoviz/topic.h"

typedef struct {
  double gx;
  double gy;
} Gradient;

// A (cells + 1) by (cells + 1) lattice of gradients, row j then column i.
typedef struct {
  Gradient *g;
  int size;
} Lattice;

static const double TAU = 6.283185307179586;

// 6u^5 - 15u^4 + 10u^3: 0 at 0 and 1 at 1, with zero slope and curvature at both ends.
static double fade(double u) { return u * u * u * (u * (u * 6.0 - 15.0) + 10.0); }

// Noise at x, from 0 to the number of cells: blend the lines through the two nearest lattice points.
static double noise_1d(const double *gradients, int count, double x, bool smooth) {
  int i = (int)x;
  if (count - 2 < i) i = count - 2;
  const double u = x - i;
  const double left = gradients[i] * u;               // what the gradient at i predicts for x
  const double right = gradients[i + 1] * (u - 1.0);  // what the gradient at i + 1 predicts
  const double weight = smooth ? fade(u) : u;
  return left + weight * (right - left);
}

// Noise at (x, y): each corner of the cell contributes its gradient's dot product with the offset to the point.
static double noise_2d(const Lattice *gradients, double x, double y) {
  const int cells = gradients->size - 1;
  int i = (int)x;
  if (cells - 1 < i) i = cells - 1;
  int j = (int)y;
  if (cells - 1 < j) j = cells - 1;
  const double u = x - i;
  const double v = y - j;
  const int w = gradients->size;
  Gradient g = gradients->g[j * w + i];
  const double corner00 = g.gx * u + g.gy * v;
  g = gradients->g[j * w + i + 1];
  const double corner10 = g.gx * (u - 1.0) + g.gy * v;
  g = gradients->g[(j + 1) * w + i];
  const double corner01 = g.gx * u + g.gy * (v - 1.0);
  g = gradients->g[(j + 1) * w + i + 1];
  const double corner11 = g.gx * (u - 1.0) + g.gy * (v - 1.0);
  const double fu = fade(u);
  const double fv = fade(v);
  const double bottom = corner00 + fu * (corner10 - corner00);
  const double top = corner01 + fu * (corner11 - corner01);
  return bottom + fv * (top - bottom);
}

// One octave of 1-D gradients.
typedef struct {
  double *g;
  int count;
} Octave;

// Sample the sum of the octaves `samples` times per cell. Octave k has 2^k times as many cells and half the
// amplitude of octave k - 1. Returns the samples.
static AvReals perlin_1d(AvPlane *plane, AvPlot *chart, const Octave *octaves, int noctaves, int samples,
                         bool smooth) {
  const double *gradients = octaves[0].g;
  const int cells = octaves[0].count - 1;
  for (int i = 0; i <= cells; i++) {
    const double xy[4] = {i - 0.25, -0.25 * gradients[i], i + 0.25, 0.25 * gradients[i]};
    av_plane_path(plane, av_format("gradient %d", i), xy, 2, false, "visited");
  }
  AvReals values = {0};
  for (int s = 0; s <= cells * samples; s++) {
    const double x = (double)s / samples;
    if (s % samples == 0 && s < cells * samples) {
      const int i = s / samples;  // a new cell: show the two lines the noise blends across it
      const double left[4] = {i, 0.0, i + 1.0, gradients[i]};
      av_plane_path(plane, "left line", left, 2, false, "frontier");
      const double right[4] = {i, -gradients[i + 1], i + 1.0, 0.0};
      av_plane_path(plane, "right line", right, 2, false, "pivot");
    }
    double total = 0.0;
    double amplitude = 1.0;
    double frequency = 1.0;
    for (int k = 0; k < noctaves; k++) {
      const double value = amplitude * noise_1d(octaves[k].g, octaves[k].count, x * frequency, smooth);
      if (chart != NULL) {
        av_plot_add(chart, av_format("octave %d", k + 1), x, value);
      }
      total += value;
      amplitude *= 0.5;
      frequency *= 2.0;
    }
    av_plane_extend(plane, "noise", x, total);
    av_push(&values, total);
  }
  av_plane_path(plane, "left line", NULL, 0, false, NULL);
  av_plane_path(plane, "right line", NULL, 0, false, NULL);
  return values;
}

static double field(void *context, double x, double y) { return noise_2d((const Lattice *)context, x, y); }

// Fill the table with the noise at the centres of `samples` by `samples` squares in every cell, then colour the
// whole plane.
static void perlin_2d(AvPlane *plane, AvGrid *table, Lattice *gradients, int samples) {
  const int cells = gradients->size - 1;
  for (int j = 0; j <= cells; j++) {
    for (int i = 0; i <= cells; i++) {
      const Gradient g = gradients->g[j * gradients->size + i];
      av_plane_add(plane, i, j);
      const double xy[4] = {i, j, i + 0.4 * g.gx, j + 0.4 * g.gy};
      av_plane_path(plane, av_format("gradient %d,%d", i, j), xy, 2, false, "visited");
    }
  }
  const int n = cells * samples;
  const int probe = av_plane_add_labelled(plane, 0.0, 0.0, "sample", "diamond");
  for (int r = 0; r < n; r++) {
    // the table's top row is the top of the plane
    const double y = (double)(2 * (n - 1 - r) + 1) / (2 * samples);
    for (int c = 0; c < n; c++) {
      const double x = (double)(2 * c + 1) / (2 * samples);
      av_plane_move(plane, probe, x, y);
      av_grid_set_real(table, r, c, noise_2d(gradients, x, y));
    }
  }
  av_plane_remove(plane, probe);
  av_plane_field(plane, 4 * cells + 1, 4 * cells + 1, field, gradients, false);
}

// k / samples written out, 5 / 2 as "2.5" and 4 / 2 as "2". `samples` must divide 100.
static const char *label(int k, int samples) {
  const int whole = k / samples;
  const int hundredths = k % samples * 100 / samples;
  if (hundredths == 0) {
    return av_format("%d", whole);
  }
  char *text = av_format("%d.%d%d", whole, hundredths / 10, hundredths % 10);
  size_t len = strlen(text);
  while (text[len - 1] == '0') {
    text[--len] = '\0';
  }
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Gradient");
  av_legend(t, "frontier", "Line of the left gradient");
  av_legend(t, "pivot", "Line of the right gradient");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const int cells = (int)av_get_int(input, "cells");
  const int samples = (int)av_get_int(input, "samples");
  if (av_get_int(input, "dimensions") == 1) {
    AvJson *spec = av_json_object();
    av_json_put(spec, "x_min", av_int(0));
    av_json_put(spec, "x_max", av_int(cells));
    av_json_put(spec, "y_min", av_int(-1));
    av_json_put(spec, "y_max", av_int(1));
    av_json_put(spec, "x_label", av_str("x"));
    av_json_put(spec, "y_label", av_str("noise"));
    AvPlane *plane = av_plane(t, "noise", spec);
    const int count = (int)av_get_int(input, "octaves");
    Octave *octaves = AV_NEW(Octave, count);
    for (int k = 0; k < count; k++) {
      octaves[k].count = (cells << k) + 1;
      octaves[k].g = AV_NEW(double, octaves[k].count);
      for (int i = 0; i < octaves[k].count; i++) {
        octaves[k].g[i] = 2.0 * av_prng_next_double(&prng) - 1.0;
      }
    }
    AvPlot *chart = NULL;
    if (count > 1) {
      const char **series = AV_NEW(const char *, count);
      for (int k = 0; k < count; k++) {
        series[k] = av_format("octave %d", k + 1);
      }
      chart = av_plot(t, "octaves", series, count, "x", "noise");
    }
    perlin_1d(plane, chart, octaves, count, samples, av_get_bool(input, "smooth"));
  } else {
    AvJson *spec = av_json_object();
    av_json_put(spec, "x_min", av_int(0));
    av_json_put(spec, "x_max", av_int(cells));
    av_json_put(spec, "y_min", av_int(0));
    av_json_put(spec, "y_max", av_int(cells));
    AvPlane *plane = av_plane(t, "noise", spec);
    Lattice gradients = {AV_NEW(Gradient, (cells + 1) * (cells + 1)), cells + 1};
    for (int j = 0; j <= cells; j++) {
      for (int i = 0; i <= cells; i++) {
        const double angle = TAU * av_prng_next_double(&prng);
        gradients.g[j * (cells + 1) + i] = (Gradient){av_cos(angle), av_sin(angle)};
      }
    }
    const int n = cells * samples;
    const char **rows = AV_NEW(const char *, n);
    const char **cols = AV_NEW(const char *, n);
    for (int r = 0; r < n; r++) {
      rows[r] = label(2 * (n - 1 - r) + 1, 2 * samples);
    }
    for (int c = 0; c < n; c++) {
      cols[c] = label(2 * c + 1, 2 * samples);
    }
    AvGrid *table = av_table(t, "samples", rows, n, cols, n);
    perlin_2d(plane, table, &gradients, samples);
  }
}

ALGOVIZ_TOPIC("simulation/perlin-noise", run);
