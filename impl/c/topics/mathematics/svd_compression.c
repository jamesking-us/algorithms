// Singular value decomposition of a small grey image, and compression by keeping its first k layers.
//
// Any m-by-n matrix A is a sum of rank-one layers sigma * u * v^T, with orthonormal columns u, orthonormal
// rows v and sigma >= 0 in decreasing order. Find them one at a time: power iteration on A^T A gives the
// row pattern v of the strongest layer, A v gives sigma * u, and subtracting the layer (deflation) leaves a
// residual whose strongest layer is the next one. Keeping the first k layers stores k * (m + n + 1)
// numbers instead of m * n, and the error is exactly what the residual still holds.
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "algoviz/topic.h"

// An m-by-n matrix, row-major: at[i * n + j].
typedef struct {
  double *at;
  int m;
  int n;
} Matrix;

enum { MAX_STEPS = 500 };         // power iteration steps allowed per layer
static const double SETTLED = 1e-12;  // a step that moves the unit vector v by less than this (squared) ends the iteration
static const double EMPTY = 1e-20;    // a residual holding less than this share of the image's energy is treated as zero
enum { SHARP = 3 };               // field samples along each side of a pixel, so that pixels show as blocks

static bool shown(int k) { return k == 1 || k == 2 || k == 4 || k == 8; }  // the ranks whose storage and error are spelled out

// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
static double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  while (true) {
    const double next = 0.5 * (r + x / r);
    if (next >= r) return r;
    r = next;
  }
}

// The number to one decimal place, written the same way in every language.
static const char *decimal(double value) {
  const int tenths = (int)(value * 10.0 + 0.5);
  return av_format("%d.%d", tenths / 10, tenths % 10);
}

static Matrix matrix_new(int m, int n) { return (Matrix){AV_NEW(double, m * n), m, n}; }

static Matrix matrix_copy(Matrix a) {
  Matrix copy = matrix_new(a.m, a.n);
  memcpy(copy.at, a.at, sizeof(double) * (size_t)(a.m * a.n));
  return copy;
}

// The sum of the squares of all entries (the squared Frobenius norm), in reading order.
static double energy(Matrix a) {
  double total = 0.0;
  for (int k = 0; k < a.m * a.n; k++) total += a.at[k] * a.at[k];
  return total;
}

static double sum_of_squares(const double *x, int n) {
  double total = 0.0;
  for (int k = 0; k < n; k++) total += x[k] * x[k];
  return total;
}

typedef struct {
  double sigma;
  double *u;
  double *v;
  int steps;
} Layer;

// Power iteration on A^T A from the unit vector v. Returns sigma, u, v and the number of steps taken.
static Layer top_layer(Matrix a, const double *start) {
  const int m = a.m, n = a.n;
  double *v = AV_NEW(double, n);
  memcpy(v, start, sizeof(double) * (size_t)n);
  double *w = AV_NEW(double, m);
  double *z = AV_NEW(double, n);
  int steps = 0;
  while (steps < MAX_STEPS) {
    steps++;
    for (int i = 0; i < m; i++) w[i] = 0.0;  // w = A v
    for (int i = 0; i < m; i++)
      for (int j = 0; j < n; j++) w[i] += a.at[i * n + j] * v[j];
    for (int j = 0; j < n; j++) z[j] = 0.0;  // z = A^T w = A^T A v
    for (int j = 0; j < n; j++)
      for (int i = 0; i < m; i++) z[j] += a.at[i * n + j] * w[i];
    const double length = square_root(sum_of_squares(z, n));
    if (length == 0.0) break;
    double moved = 0.0;
    for (int j = 0; j < n; j++) {
      z[j] /= length;
      moved += (z[j] - v[j]) * (z[j] - v[j]);
    }
    memcpy(v, z, sizeof(double) * (size_t)n);
    if (moved <= SETTLED) break;
  }
  double *u = AV_NEW(double, m);  // u = A v / sigma
  for (int i = 0; i < m; i++)
    for (int j = 0; j < n; j++) u[i] += a.at[i * n + j] * v[j];
  const double sigma = square_root(sum_of_squares(u, m));
  if (sigma > 0.0)
    for (int i = 0; i < m; i++) u[i] /= sigma;
  return (Layer){sigma, u, v, steps};
}

// The value rounded to two decimal places, for display.
static double hundredths(double value) {
  const int steps = (int)(fabs(value) * 100.0 + 0.5);
  if (steps == 0) return 0.0;
  return value < 0.0 ? -steps / 100.0 : steps / 100.0;
}

// The matrix entry under (x, y), row 0 along the top, each entry a square block.
static double pixel(void *context, double x, double y) {
  const Matrix *a = context;
  const int m = a->m, n = a->n;
  const int row_up = (int)(y + 0.5);
  const int col = (int)(x + 0.5);
  const int r = m - 1 - (m - 1 < row_up ? m - 1 : row_up);
  const int c = n - 1 < col ? n - 1 : col;
  return hundredths(a->at[r * n + c]);
}

// Colour the plane with the matrix, row 0 along the top, each entry a square block.
static void show(AvPlane *plane, Matrix *a, double lo, double hi) {
  av_plane_field_scaled(plane, SHARP * a->n, SHARP * a->m, pixel, a, false, lo, hi);
}

static double brightest_of(Matrix image) {
  double brightest = image.at[0];
  for (int k = 0; k < image.m * image.n; k++)
    if (brightest < image.at[k]) brightest = image.at[k];
  return brightest;
}

// Peel off up to `ranks` layers, showing each, and return their singular values.
static AvReals svd_compression(Matrix image, int ranks, AvPrng *prng, AvPlane *sum_view, AvPlane *residual_view,
                               AvGrid *table, AvTracer *t) {
  const int m = image.m, n = image.n;
  Matrix residual = matrix_copy(image);
  Matrix approx = matrix_new(m, n);
  const double total = energy(image);
  const double brightest = brightest_of(image);
  AvReals sigmas = {0};
  double *start = AV_NEW(double, n);
  for (int k = 1; k <= ranks; k++) {
    for (int j = 0; j < n; j++) {
      const double draw = av_prng_next_double(prng);
      start[j] = 2.0 * draw - 1.0;
    }
    const double length = square_root(sum_of_squares(start, n));
    for (int j = 0; j < n; j++) start[j] /= length;
    const Layer layer = top_layer(residual, start);
    av_push(&sigmas, layer.sigma);
    for (int i = 0; i < m; i++) {
      for (int j = 0; j < n; j++) {
        const double part = layer.sigma * layer.u[i] * layer.v[j];
        residual.at[i * n + j] -= part;
        approx.at[i * n + j] += part;
      }
    }
    show(sum_view, &approx, 0.0, brightest);
    show(residual_view, &residual, -brightest / 4.0, brightest / 4.0);
    const double left = energy(residual);
    const bool done = left <= EMPTY * total;  // nothing left but rounding error
    const double error = done ? 0.0 : 100.0 * square_root(left / total);
    const int numbers = k * (m + n + 1);
    const int row = av_grid_add_row(table, av_format("%d", k));
    av_grid_set_real(table, row, 0, layer.sigma);
    av_grid_set(table, row, 1, layer.steps);
    av_grid_set_real(table, row, 2, error);
    av_grid_set(table, row, 3, numbers);
    av_set(t, "rank", av_int(k));
    if (shown(k))
      av_notef(t, "Rank %d: %d numbers instead of %d, error %s%%", k, numbers, m * n, decimal(error));
    if (done) {
      av_notef(t, "Nothing is left: the image has rank %d, and %d layers rebuild it exactly", k, k);
      break;
    }
  }
  return sigmas;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Matrix image;
  if (av_has(input, "image")) {
    const AvJson *rows = av_get(input, "image");
    image = matrix_new(av_len(rows), av_len(av_at(rows, 0)));
    for (int r = 0; r < image.m; r++) {
      for (int c = 0; c < image.n; c++) image.at[r * image.n + c] = av_at_real(av_at(rows, r), c);
    }
  } else {  // random grey levels
    const int levels = (int)av_get_int(input, "levels");
    const int width = (int)av_get_int(input, "width");
    const int height = (int)av_get_int(input, "height");
    image = matrix_new(height, width);
    for (int r = 0; r < height; r++) {
      for (int c = 0; c < width; c++) image.at[r * width + c] = (double)av_prng_next_int(&prng, levels);
    }
  }
  const int m = image.m, n = image.n;
  AvJson *spec = av_json_object();
  av_json_put(spec, "x_min", av_real(-0.5));
  av_json_put(spec, "x_max", av_real(n - 0.5));
  av_json_put(spec, "y_min", av_real(-0.5));
  av_json_put(spec, "y_max", av_real(m - 0.5));
  AvPlane *original = av_plane(t, "image", spec);
  AvPlane *sum_view = av_plane(t, "sum of layers", spec);
  AvPlane *residual_view = av_plane(t, "residual", spec);
  static const char *const no_rows[1] = {""};
  AvGrid *table = av_table(t, "layers", no_rows, 0, ((const char *[]){"sigma", "steps", "error %", "numbers"}), 4);
  const double brightest = brightest_of(image);
  if (brightest == 0.0) {
    av_note(t, "The image is black all over: there is nothing to compress");
    return;
  }
  show(original, &image, 0.0, brightest);
  av_notef(t, "The image: %d rows of %d grey levels, %d numbers", m, n, m * n);
  svd_compression(image, (int)av_get_int(input, "ranks"), &prng, sum_view, residual_view, table, t);
}

ALGOVIZ_TOPIC("mathematics/svd-compression", run);
