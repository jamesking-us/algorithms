// Singular value decomposition of a small grey image, and compression by keeping its first k layers.
//
// Any m-by-n matrix A is a sum of rank-one layers sigma * u * v^T, with orthonormal columns u, orthonormal
// rows v and sigma >= 0 in decreasing order. Find them one at a time: power iteration on A^T A gives the
// row pattern v of the strongest layer, A v gives sigma * u, and subtracting the layer (deflation) leaves a
// residual whose strongest layer is the next one. Keeping the first k layers stores k * (m + n + 1)
// numbers instead of m * n, and the error is exactly what the residual still holds.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Matrix = std::vector<std::vector<double>>;

constexpr int MAX_STEPS = 500;      // power iteration steps allowed per layer
constexpr double SETTLED = 1e-12;   // a step that moves the unit vector v by less than this (squared) ends the iteration
constexpr double EMPTY = 1e-20;     // a residual holding less than this share of the image's energy is treated as zero
constexpr int SHARP = 3;            // field samples along each side of a pixel, so that pixels show as blocks

bool shown(int k) { return k == 1 || k == 2 || k == 4 || k == 8; }  // the ranks whose storage and error are spelled out

// Newton's method from above: each step lands nearer the root, until it stops getting smaller.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double r = x > 1.0 ? x : 1.0;
  while (true) {
    const double next = 0.5 * (r + x / r);
    if (next >= r) return r;
    r = next;
  }
}

// The number to one decimal place, written the same way in every language.
std::string decimal(double value) {
  const int tenths = static_cast<int>(value * 10.0 + 0.5);
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

// The sum of the squares of all entries (the squared Frobenius norm), in reading order.
double energy(const Matrix& a) {
  double total = 0.0;
  for (const auto& row : a)
    for (double x : row) total += x * x;
  return total;
}

double sum_of_squares(const std::vector<double>& x) {
  double total = 0.0;
  for (double value : x) total += value * value;
  return total;
}

struct Layer {
  double sigma;
  std::vector<double> u;
  std::vector<double> v;
  int steps;
};

// Power iteration on A^T A from the unit vector v. Returns sigma, u, v and the number of steps taken.
Layer top_layer(const Matrix& a, std::vector<double> v) {
  const std::size_t m = a.size(), n = a[0].size();
  int steps = 0;
  while (steps < MAX_STEPS) {
    steps++;
    std::vector<double> w(m, 0.0);  // w = A v
    for (std::size_t i = 0; i < m; i++)
      for (std::size_t j = 0; j < n; j++) w[i] += a[i][j] * v[j];
    std::vector<double> z(n, 0.0);  // z = A^T w = A^T A v
    for (std::size_t j = 0; j < n; j++)
      for (std::size_t i = 0; i < m; i++) z[j] += a[i][j] * w[i];
    const double length = square_root(sum_of_squares(z));
    if (length == 0.0) break;
    double moved = 0.0;
    for (std::size_t j = 0; j < n; j++) {
      z[j] /= length;
      moved += (z[j] - v[j]) * (z[j] - v[j]);
    }
    v = z;
    if (moved <= SETTLED) break;
  }
  std::vector<double> u(m, 0.0);  // u = A v / sigma
  for (std::size_t i = 0; i < m; i++)
    for (std::size_t j = 0; j < n; j++) u[i] += a[i][j] * v[j];
  const double sigma = square_root(sum_of_squares(u));
  if (sigma > 0.0)
    for (double& x : u) x /= sigma;
  return {sigma, u, v, steps};
}

// The value rounded to two decimal places, for display.
double hundredths(double value) {
  const int steps = static_cast<int>(std::abs(value) * 100.0 + 0.5);
  if (steps == 0) return 0.0;
  return value < 0.0 ? -steps / 100.0 : steps / 100.0;
}

// Colour the plane with the matrix, row 0 along the top, each entry a square block.
void show(TracedPlane& plane, const Matrix& a, double lo, double hi) {
  const int m = static_cast<int>(a.size()), n = static_cast<int>(a[0].size());
  plane.set_field(
      SHARP * n, SHARP * m,
      [&](double x, double y) {
        const int r = m - 1 - std::min(m - 1, static_cast<int>(y + 0.5));
        const int c = std::min(n - 1, static_cast<int>(x + 0.5));
        return hundredths(a[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)]);
      },
      false, lo, hi);
}

double brightest_of(const Matrix& image) {
  double brightest = image[0][0];
  for (const auto& row : image)
    for (double x : row) brightest = std::max(brightest, x);
  return brightest;
}

// Peel off up to `ranks` layers, showing each, and return their singular values.
std::vector<double> svd_compression(const Matrix& image, int ranks, Prng& prng, TracedPlane& sum_view,
                                    TracedPlane& residual_view, TracedGrid& table, Tracer& t) {
  const int m = static_cast<int>(image.size()), n = static_cast<int>(image[0].size());
  Matrix residual = image;
  Matrix approx(static_cast<std::size_t>(m), std::vector<double>(static_cast<std::size_t>(n), 0.0));
  const double total = energy(image);
  const double brightest = brightest_of(image);
  std::vector<double> sigmas;
  for (int k = 1; k <= ranks; k++) {
    std::vector<double> start;
    for (int j = 0; j < n; j++) {
      const double draw = prng.next_double();
      start.push_back(2.0 * draw - 1.0);
    }
    const double length = square_root(sum_of_squares(start));
    for (double& x : start) x /= length;
    const Layer layer = top_layer(residual, start);
    sigmas.push_back(layer.sigma);
    for (std::size_t i = 0; i < static_cast<std::size_t>(m); i++) {
      for (std::size_t j = 0; j < static_cast<std::size_t>(n); j++) {
        const double part = layer.sigma * layer.u[i] * layer.v[j];
        residual[i][j] -= part;
        approx[i][j] += part;
      }
    }
    show(sum_view, approx, 0.0, brightest);
    show(residual_view, residual, -brightest / 4.0, brightest / 4.0);
    const double left = energy(residual);
    const bool done = left <= EMPTY * total;  // nothing left but rounding error
    const double error = done ? 0.0 : 100.0 * square_root(left / total);
    const int numbers = k * (m + n + 1);
    const int row = table.add_row(std::to_string(k));
    table.set_real(row, 0, layer.sigma);
    table.set(row, 1, layer.steps);
    table.set_real(row, 2, error);
    table.set(row, 3, numbers);
    t.set("rank", k);
    if (shown(k))
      t.note("Rank " + std::to_string(k) + ": " + std::to_string(numbers) + " numbers instead of " +
             std::to_string(m * n) + ", error " + decimal(error) + "%");
    if (done) {
      t.note("Nothing is left: the image has rank " + std::to_string(k) + ", and " + std::to_string(k) +
             " layers rebuild it exactly");
      break;
    }
  }
  return sigmas;
}

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  Matrix image;
  if (input.contains("image")) {
    for (const Json& row : input["image"].as_array()) {
      std::vector<double> values;
      for (const Json& x : row.as_array()) values.push_back(x.as_double());
      image.push_back(values);
    }
  } else {  // random grey levels
    const int levels = static_cast<int>(input["levels"].as_int());
    const int width = static_cast<int>(input["width"].as_int());
    const int height = static_cast<int>(input["height"].as_int());
    for (int r = 0; r < height; r++) {
      std::vector<double> values;
      for (int c = 0; c < width; c++) values.push_back(static_cast<double>(prng.next_int(levels)));
      image.push_back(values);
    }
  }
  const int m = static_cast<int>(image.size()), n = static_cast<int>(image[0].size());
  const Json spec(Json::Object{{"x_min", -0.5}, {"x_max", n - 0.5}, {"y_min", -0.5}, {"y_max", m - 0.5}});
  TracedPlane original = t.plane("image", spec);
  TracedPlane sum_view = t.plane("sum of layers", spec);
  TracedPlane residual_view = t.plane("residual", spec);
  TracedGrid table = t.table("layers", {}, {"sigma", "steps", "error %", "numbers"});
  const double brightest = brightest_of(image);
  if (brightest == 0.0) {
    t.note("The image is black all over: there is nothing to compress");
    return;
  }
  show(original, image, 0.0, brightest);
  t.note("The image: " + std::to_string(m) + " rows of " + std::to_string(n) + " grey levels, " +
         std::to_string(m * n) + " numbers");
  svd_compression(image, static_cast<int>(input["ranks"].as_int()), prng, sum_view, residual_view, table, t);
}

ALGOVIZ_TOPIC("mathematics/svd-compression", run)

}  // namespace
