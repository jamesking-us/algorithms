// The diamond-square algorithm: a random landscape on a (2^k + 1) by (2^k + 1) grid of heights, coarse to fine.
//
// Start with the four corners. Then, while the squares are bigger than one cell, halve them in two steps. The
// diamond step sets the middle of every square to the average of its four corners plus a random offset. The square
// step sets the middle of every edge to the average of the points above, right, below and left of it (three on the
// border of the grid) plus a random offset. Every pass the offsets shrink by the roughness factor, so big hills come
// first and small bumps last.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int AROUND[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};  // above, right, below, left

using Heights = std::vector<std::vector<double>>;

// A random number between -amplitude and amplitude.
double offset(double amplitude, Prng& prng) { return (2.0 * prng.next_double() - 1.0) * amplitude; }

// The middle of every step-by-step square: the average of its corners plus an offset.
void diamond_step(TracedGrid& heights, Heights& h, int step, double amplitude, Prng& prng) {
  const int n = static_cast<int>(h.size());
  const int half = step / 2;
  for (int r = half; r < n; r += step) {
    for (int c = half; c < n; c += step) {
      const double average =
          (h[r - half][c - half] + h[r - half][c + half] + h[r + half][c + half] + h[r + half][c - half]) / 4.0;
      h[r][c] = average + offset(amplitude, prng);
      heights.set_real(r, c, h[r][c]);
      heights.mark(r, c, "frontier");
    }
  }
}

// The middle of every edge: the average of the points half a step away that exist, plus an offset.
void square_step(TracedGrid& heights, Heights& h, int step, double amplitude, Prng& prng) {
  const int n = static_cast<int>(h.size());
  const int half = step / 2;
  for (int r = 0; r < n; r += half) {
    for (int c = (r + half) % step; c < n; c += step) {
      double total = 0.0;
      int count = 0;
      for (const auto& around : AROUND) {
        const int nr = r + around[0] * half;
        const int nc = c + around[1] * half;
        if (nr >= 0 && nr < n && nc >= 0 && nc < n) {
          total += h[nr][nc];
          count++;
        }
      }
      h[r][c] = total / count + offset(amplitude, prng);
      heights.set_real(r, c, h[r][c]);
    }
  }
}

// Draw the heights known so far, every `step`th row and column, as a landscape. Row 0 of the grid is the far edge
// of the plane.
void show_landscape(TracedPlane& plane, const Heights& h, int step) {
  const int n = static_cast<int>(h.size());
  const int points = (n - 1) / step + 1;
  plane.set_field(
      points, points, [&](double x, double y) { return h[n - 1 - static_cast<int>(y)][static_cast<int>(x)]; }, true);
}

// Fill in every height, pass by pass.
void diamond_square(TracedGrid& heights, TracedPlane& plane, Tracer& t, Heights& h, double amplitude,
                    double roughness, Prng& prng) {
  const int n = static_cast<int>(h.size());
  int step = n - 1;
  show_landscape(plane, h, step);
  while (step > 1) {
    t.set("step", step);
    t.set("offsets up to", amplitude);
    diamond_step(heights, h, step, amplitude, prng);
    square_step(heights, h, step, amplitude, prng);
    step /= 2;
    amplitude *= roughness;
    show_landscape(plane, h, step);
  }
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Corner");
  t.legend("frontier", "Set by a diamond step");
  const int n = static_cast<int>(input["size"].as_int());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  std::vector<std::string> labels;
  for (int k = 0; k < n; k++) labels.push_back(std::to_string(k));
  TracedGrid heights = t.table("heights", labels, labels);
  TracedPlane plane =
      t.plane("landscape", Json(Json::Object{{"x_min", 0}, {"x_max", n - 1}, {"y_min", 0}, {"y_max", n - 1}}));
  Heights h(static_cast<std::size_t>(n), std::vector<double>(static_cast<std::size_t>(n), 0.0));
  const int corners[4][2] = {{0, 0}, {0, n - 1}, {n - 1, n - 1}, {n - 1, 0}};
  for (int k = 0; k < 4; k++) {
    const int r = corners[k][0];
    const int c = corners[k][1];
    h[r][c] = input["corners"][k].as_double();
    heights.set_real(r, c, h[r][c]);
    heights.mark(r, c, "done");
  }
  const double roughness = input["roughness"].as_double();
  t.set("roughness", roughness);
  diamond_square(heights, plane, t, h, input["amplitude"].as_double(), roughness, prng);
}

ALGOVIZ_TOPIC("simulation/diamond-square", run)

}  // namespace
