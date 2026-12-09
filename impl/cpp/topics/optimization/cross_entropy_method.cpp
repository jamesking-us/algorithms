// Cross-entropy method: sample from a Gaussian, keep the best samples, refit the Gaussian to them, repeat.
#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int OUTLINE = 24;  // corners of the polygon drawn for the Gaussian's outline

struct Hill {
  double cx, cy, tall, wide;
};

// The landscape: a sum of smooth hills. Higher is better.
double height(const std::vector<Hill>& hills, double x, double y) {
  double total = 0.0;
  for (const Hill& hill : hills) {
    const double dx = x - hill.cx;
    const double dy = y - hill.cy;
    total += hill.tall * fmath::exp(-(dx * dx + dy * dy) / (2.0 * hill.wide * hill.wide));
  }
  return total;
}

// The square root by Newton's iteration, written out so that all four languages get the same digits.
// Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
// spreads and radii met here. In your own code, call std::sqrt.
double square_root(double value) {
  if (value <= 0.0) return 0.0;
  double root = (value + 1.0) / 2.0;  // never below the true root
  for (int step = 0; step < 60; step++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

// Two independent standard normal numbers from two uniform ones (the Box-Muller transform).
std::pair<double, double> gaussian_pair(Prng& prng) {
  const double u = 1.0 - prng.next_double();  // in (0, 1], so its logarithm is finite
  const double v = prng.next_double();
  const double radius = square_root(-2.0 * fmath::log(u));
  const double angle = 2.0 * fmath::PI * v;
  return {radius * fmath::cos(angle), radius * fmath::sin(angle)};
}

// The ellipse two spreads out from the mean along each axis: most samples land inside it.
std::vector<std::pair<double, double>> outline(double mx, double my, double sx, double sy) {
  std::vector<std::pair<double, double>> points;
  for (int k = 0; k < OUTLINE; k++) {
    const double angle = 2.0 * fmath::PI * k / OUTLINE;
    points.emplace_back(mx + 2.0 * sx * fmath::cos(angle), my + 2.0 * sy * fmath::sin(angle));
  }
  return points;
}

// Sample numbers from the highest value to the lowest. Of equal values the earlier sample comes first.
std::vector<int> best_first(const std::vector<double>& values) {
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(values.size()); i++) order.push_back(i);
  for (int i = 1; i < static_cast<int>(order.size()); i++) {
    for (int k = i; k > 0 && values[order[k]] > values[order[k - 1]]; k--) std::swap(order[k], order[k - 1]);
  }
  return order;
}

// Run the given number of generations. Return the final mean.
std::pair<double, double> cross_entropy(TracedPlane& plane, TracedPlot& chart, Tracer& t,
                                        const std::vector<Hill>& hills, std::pair<double, double> mean,
                                        std::pair<double, double> spread, int samples, int elite, double smoothing,
                                        int generations, Prng& prng) {
  double mx = mean.first;
  double my = mean.second;
  double sx = spread.first;
  double sy = spread.second;
  const int centre = plane.add(mx, my, "mean", "diamond");
  plane.path("two spreads", outline(mx, my, sx, sy), true, "frontier");
  std::vector<int> population;

  for (int generation = 1; generation <= generations; generation++) {
    t.set("generation", generation);
    plane.remove_all(population);
    // Sample a generation from the current Gaussian, kept on the map.
    population.clear();
    std::vector<double> values;
    for (int s = 0; s < samples; s++) {
      const auto [zx, zy] = gaussian_pair(prng);
      const double x = std::min(std::max(mx + sx * zx, plane.x_min()), plane.x_max());
      const double y = std::min(std::max(my + sy * zy, plane.y_min()), plane.y_max());
      population.push_back(plane.add(x, y));
      values.push_back(height(hills, x, y));
    }

    // Keep the elite: the best `elite` samples.
    const std::vector<int> order = best_first(values);
    std::vector<int> chosen_points;
    std::vector<int> other_points;
    for (int k = 0; k < samples; k++) (k < elite ? chosen_points : other_points).push_back(population[order[k]]);
    plane.mark_all(chosen_points, "done");
    plane.mark_all(other_points, "rejected");
    chart.add("best sample", generation, values[order[0]]);

    // Refit: the mean and spread of the elite, blended with the old ones by the smoothing weight.
    double sum_x = 0.0;
    double sum_y = 0.0;
    for (int k = 0; k < elite; k++) {
      sum_x += plane.x(population[order[k]]);
      sum_y += plane.y(population[order[k]]);
    }
    const double fit_x = sum_x / elite;
    const double fit_y = sum_y / elite;
    double square_x = 0.0;
    double square_y = 0.0;
    for (int k = 0; k < elite; k++) {
      const double dx = plane.x(population[order[k]]) - fit_x;
      const double dy = plane.y(population[order[k]]) - fit_y;
      square_x += dx * dx;
      square_y += dy * dy;
    }
    mx = smoothing * fit_x + (1.0 - smoothing) * mx;
    my = smoothing * fit_y + (1.0 - smoothing) * my;
    sx = smoothing * square_root(square_x / elite) + (1.0 - smoothing) * sx;
    sy = smoothing * square_root(square_y / elite) + (1.0 - smoothing) * sy;
    plane.move(centre, mx, my);
    plane.path("two spreads", outline(mx, my, sx, sy), true, "frontier");
    t.set("spread x", sx);
    t.set("spread y", sy);
    chart.add("height at the mean", generation, height(hills, mx, my));
  }

  plane.mark(centre, "path");
  return {mx, my};
}

void run(const Json& input, Tracer& t) {
  std::vector<Hill> hills;
  for (const Json& hill : input["hills"].as_array()) {
    hills.push_back({hill[0].as_double(), hill[1].as_double(), hill[2].as_double(), hill[3].as_double()});
  }
  TracedPlane plane = t.plane("landscape", input["plane"]);
  plane.set_field(33, 33, [&](double x, double y) { return height(hills, x, y); }, true);
  t.legend("done", "Elite");
  t.legend("rejected", "Not elite");
  t.legend("frontier", "Two spreads from the mean");
  TracedPlot chart = t.plot("progress", {"best sample", "height at the mean"}, "generation", "height");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  cross_entropy(plane, chart, t, hills, {input["mean"][0].as_double(), input["mean"][1].as_double()},
                {input["spread"][0].as_double(), input["spread"][1].as_double()},
                static_cast<int>(input["samples"].as_int()), static_cast<int>(input["elite"].as_int()),
                input["smoothing"].as_double(), static_cast<int>(input["generations"].as_int()), prng);
}

ALGOVIZ_TOPIC("optimization/cross-entropy-method", run);

}  // namespace
