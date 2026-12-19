// The diamond-square algorithm: a random landscape on a (2^k + 1) by (2^k + 1) grid of heights, coarse to fine.
//
// Start with the four corners. Then, while the squares are bigger than one cell, halve them in two steps. The
// diamond step sets the middle of every square to the average of its four corners plus a random offset. The square
// step sets the middle of every edge to the average of the points above, right, below and left of it (three on the
// border of the grid) plus a random offset. Every pass the offsets shrink by the roughness factor, so big hills come
// first and small bumps last.
#include "algoviz/topic.h"

static const int AROUND[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};  // above, right, below, left

// An n-by-n grid of heights, row by row.
typedef struct {
  double *h;
  int n;
} Heights;

#define H(heights, r, c) ((heights)->h[(r) * (heights)->n + (c)])

// A random number between -amplitude and amplitude.
static double offset(double amplitude, AvPrng *prng) { return (2.0 * av_prng_next_double(prng) - 1.0) * amplitude; }

// The middle of every step-by-step square: the average of its corners plus an offset.
static void diamond_step(AvGrid *heights, Heights *h, int step, double amplitude, AvPrng *prng) {
  const int n = h->n;
  const int half = step / 2;
  for (int r = half; r < n; r += step) {
    for (int c = half; c < n; c += step) {
      const double average =
          (H(h, r - half, c - half) + H(h, r - half, c + half) + H(h, r + half, c + half) + H(h, r + half, c - half)) /
          4.0;
      H(h, r, c) = average + offset(amplitude, prng);
      av_grid_set_real(heights, r, c, H(h, r, c));
      av_grid_mark(heights, r, c, "frontier");
    }
  }
}

// The middle of every edge: the average of the points half a step away that exist, plus an offset.
static void square_step(AvGrid *heights, Heights *h, int step, double amplitude, AvPrng *prng) {
  const int n = h->n;
  const int half = step / 2;
  for (int r = 0; r < n; r += half) {
    for (int c = (r + half) % step; c < n; c += step) {
      double total = 0.0;
      int count = 0;
      for (int k = 0; k < 4; k++) {
        const int nr = r + AROUND[k][0] * half;
        const int nc = c + AROUND[k][1] * half;
        if (nr >= 0 && nr < n && nc >= 0 && nc < n) {
          total += H(h, nr, nc);
          count++;
        }
      }
      H(h, r, c) = total / count + offset(amplitude, prng);
      av_grid_set_real(heights, r, c, H(h, r, c));
    }
  }
}

static double landscape(void *context, double x, double y) {
  const Heights *h = context;
  return H(h, h->n - 1 - (int)y, (int)x);
}

// Draw the heights known so far, every `step`th row and column, as a landscape. Row 0 of the grid is the far edge
// of the plane.
static void show_landscape(AvPlane *plane, Heights *h, int step) {
  const int n = h->n;
  const int points = (n - 1) / step + 1;
  av_plane_field(plane, points, points, landscape, h, true);
}

// Fill in every height, pass by pass.
static void diamond_square(AvGrid *heights, AvPlane *plane, AvTracer *t, Heights *h, double amplitude,
                           double roughness, AvPrng *prng) {
  const int n = h->n;
  int step = n - 1;
  show_landscape(plane, h, step);
  while (step > 1) {
    av_set(t, "step", av_int(step));
    av_set(t, "offsets up to", av_real(amplitude));
    diamond_step(heights, h, step, amplitude, prng);
    square_step(heights, h, step, amplitude, prng);
    step /= 2;
    amplitude *= roughness;
    show_landscape(plane, h, step);
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Corner");
  av_legend(t, "frontier", "Set by a diamond step");
  const int n = (int)av_get_int(input, "size");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const char **labels = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) labels[k] = av_format("%d", k);
  AvGrid *heights = av_table(t, "heights", labels, n, labels, n);
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_int(0));
  av_json_put(spec, "x_max", av_int(n - 1));
  av_json_put(spec, "y_min", av_int(0));
  av_json_put(spec, "y_max", av_int(n - 1));
  AvPlane *plane = av_plane(t, "landscape", spec);
  Heights h = {AV_NEW(double, n * n), n};
  const int corners[4][2] = {{0, 0}, {0, n - 1}, {n - 1, n - 1}, {n - 1, 0}};
  for (int k = 0; k < 4; k++) {
    const int r = corners[k][0];
    const int c = corners[k][1];
    H(&h, r, c) = av_at_real(av_get(input, "corners"), k);
    av_grid_set_real(heights, r, c, H(&h, r, c));
    av_grid_mark(heights, r, c, "done");
  }
  const double roughness = av_get_real(input, "roughness");
  av_set(t, "roughness", av_real(roughness));
  diamond_square(heights, plane, t, &h, av_get_real(input, "amplitude"), roughness, &prng);
}

ALGOVIZ_TOPIC("simulation/diamond-square", run);
