// Perlin noise: smooth random-looking values from random gradients fixed at the points of a lattice.
//
// Each lattice point gets a random gradient: a slope in one dimension, a unit vector in two. The
// noise at a point between lattice points blends what the gradients of the surrounding lattice
// points predict for it, weighting them with the fade curve 6u^5 - 15u^4 + 10u^3, which is flat at
// both ends so that the pieces join without kinks. The noise is 0 at every lattice point. Adding
// octaves, copies at double the frequency and half the amplitude, gives finer detail.
#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Gradient = std::pair<double, double>;
using Lattice = std::vector<std::vector<Gradient>>;

const double TAU = 6.283185307179586;

// 6u^5 - 15u^4 + 10u^3: 0 at 0 and 1 at 1, with zero slope and curvature at both ends.
double fade(double u) { return u * u * u * (u * (u * 6.0 - 15.0) + 10.0); }

// Noise at x, from 0 to the number of cells: blend the lines through the two nearest lattice points.
double noise_1d(const std::vector<double>& gradients, double x, bool smooth) {
  const int i = std::min(static_cast<int>(x), static_cast<int>(gradients.size()) - 2);
  const double u = x - i;
  const double left = gradients[i] * u;            // what the gradient at i predicts for x
  const double right = gradients[i + 1] * (u - 1.0);  // what the gradient at i + 1 predicts
  const double weight = smooth ? fade(u) : u;
  return left + weight * (right - left);
}

// Noise at (x, y): each corner of the cell contributes its gradient's dot product with the offset to the point.
double noise_2d(const Lattice& gradients, double x, double y) {
  const int cells = static_cast<int>(gradients.size()) - 1;
  const int i = std::min(static_cast<int>(x), cells - 1);
  const int j = std::min(static_cast<int>(y), cells - 1);
  const double u = x - i;
  const double v = y - j;
  auto [gx, gy] = gradients[j][i];
  const double corner00 = gx * u + gy * v;
  std::tie(gx, gy) = gradients[j][i + 1];
  const double corner10 = gx * (u - 1.0) + gy * v;
  std::tie(gx, gy) = gradients[j + 1][i];
  const double corner01 = gx * u + gy * (v - 1.0);
  std::tie(gx, gy) = gradients[j + 1][i + 1];
  const double corner11 = gx * (u - 1.0) + gy * (v - 1.0);
  const double fu = fade(u);
  const double fv = fade(v);
  const double bottom = corner00 + fu * (corner10 - corner00);
  const double top = corner01 + fu * (corner11 - corner01);
  return bottom + fv * (top - bottom);
}

// Sample the sum of the octaves `samples` times per cell. Octave k has 2^k times as many cells and half the
// amplitude of octave k - 1. Returns the samples.
std::vector<double> perlin_1d(TracedPlane& plane, TracedPlot* chart, const std::vector<std::vector<double>>& octaves,
                              int samples, bool smooth) {
  const std::vector<double>& gradients = octaves[0];
  const int cells = static_cast<int>(gradients.size()) - 1;
  for (int i = 0; i <= cells; i++) {
    plane.path("gradient " + std::to_string(i), {{i - 0.25, -0.25 * gradients[i]}, {i + 0.25, 0.25 * gradients[i]}},
               false, "visited");
  }
  std::vector<double> values;
  for (int s = 0; s <= cells * samples; s++) {
    const double x = static_cast<double>(s) / samples;
    if (s % samples == 0 && s < cells * samples) {
      const int i = s / samples;  // a new cell: show the two lines the noise blends across it
      plane.path("left line", {{i, 0.0}, {i + 1.0, gradients[i]}}, false, "frontier");
      plane.path("right line", {{i, -gradients[i + 1]}, {i + 1.0, 0.0}}, false, "pivot");
    }
    double total = 0.0;
    double amplitude = 1.0;
    double frequency = 1.0;
    for (int k = 0; k < static_cast<int>(octaves.size()); k++) {
      const double value = amplitude * noise_1d(octaves[k], x * frequency, smooth);
      if (chart != nullptr) {
        chart->add("octave " + std::to_string(k + 1), x, value);
      }
      total += value;
      amplitude *= 0.5;
      frequency *= 2.0;
    }
    plane.extend("noise", x, total);
    values.push_back(total);
  }
  plane.path("left line", {});
  plane.path("right line", {});
  return values;
}

// Fill the table with the noise at the centres of `samples` by `samples` squares in every cell, then colour the
// whole plane.
void perlin_2d(TracedPlane& plane, TracedGrid& table, const Lattice& gradients, int samples) {
  const int cells = static_cast<int>(gradients.size()) - 1;
  for (int j = 0; j <= cells; j++) {
    for (int i = 0; i <= cells; i++) {
      const auto [gx, gy] = gradients[j][i];
      plane.add(i, j);
      plane.path("gradient " + std::to_string(i) + "," + std::to_string(j), {{i, j}, {i + 0.4 * gx, j + 0.4 * gy}},
                 false, "visited");
    }
  }
  const int n = cells * samples;
  const int probe = plane.add(0.0, 0.0, "sample", "diamond");
  for (int r = 0; r < n; r++) {
    // the table's top row is the top of the plane
    const double y = static_cast<double>(2 * (n - 1 - r) + 1) / (2 * samples);
    for (int c = 0; c < n; c++) {
      const double x = static_cast<double>(2 * c + 1) / (2 * samples);
      plane.move(probe, x, y);
      table.set_real(r, c, noise_2d(gradients, x, y));
    }
  }
  plane.remove(probe);
  plane.set_field(4 * cells + 1, 4 * cells + 1, [&](double x, double y) { return noise_2d(gradients, x, y); });
}

// k / samples written out, 5 / 2 as "2.5" and 4 / 2 as "2". `samples` must divide 100.
std::string label(int k, int samples) {
  const int whole = k / samples;
  const int hundredths = k % samples * 100 / samples;
  if (hundredths == 0) {
    return std::to_string(whole);
  }
  std::string text = std::to_string(whole) + "." + std::to_string(hundredths / 10) + std::to_string(hundredths % 10);
  while (text.back() == '0') {
    text.pop_back();
  }
  return text;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Gradient");
  t.legend("frontier", "Line of the left gradient");
  t.legend("pivot", "Line of the right gradient");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int cells = static_cast<int>(input["cells"].as_int());
  const int samples = static_cast<int>(input["samples"].as_int());
  if (input["dimensions"].as_int() == 1) {
    TracedPlane plane = t.plane("noise", Json(Json::Object{{"x_min", 0}, {"x_max", cells}, {"y_min", -1}, {"y_max", 1},
                                                           {"x_label", "x"}, {"y_label", "noise"}}));
    const int count = static_cast<int>(input["octaves"].as_int());
    std::vector<std::vector<double>> octaves;
    for (int k = 0; k < count; k++) {
      std::vector<double> gradients;
      for (int i = 0; i < (cells << k) + 1; i++) {
        gradients.push_back(2.0 * prng.next_double() - 1.0);
      }
      octaves.push_back(gradients);
    }
    std::optional<TracedPlot> chart;
    if (count > 1) {
      std::vector<std::string> series;
      for (int k = 0; k < count; k++) {
        series.push_back("octave " + std::to_string(k + 1));
      }
      chart.emplace(t.plot("octaves", series, "x", "noise"));
    }
    perlin_1d(plane, chart ? &*chart : nullptr, octaves, samples, input["smooth"].as_bool());
  } else {
    TracedPlane plane =
        t.plane("noise", Json(Json::Object{{"x_min", 0}, {"x_max", cells}, {"y_min", 0}, {"y_max", cells}}));
    Lattice gradients(static_cast<std::size_t>(cells + 1));
    for (auto& row : gradients) {
      for (int i = 0; i <= cells; i++) {
        const double angle = TAU * prng.next_double();
        row.emplace_back(fmath::cos(angle), fmath::sin(angle));
      }
    }
    const int n = cells * samples;
    std::vector<std::string> rows;
    std::vector<std::string> cols;
    for (int r = 0; r < n; r++) {
      rows.push_back(label(2 * (n - 1 - r) + 1, 2 * samples));
    }
    for (int c = 0; c < n; c++) {
      cols.push_back(label(2 * c + 1, 2 * samples));
    }
    TracedGrid table = t.table("samples", rows, cols);
    perlin_2d(plane, table, gradients, samples);
  }
}

ALGOVIZ_TOPIC("simulation/perlin-noise", run)

}  // namespace
