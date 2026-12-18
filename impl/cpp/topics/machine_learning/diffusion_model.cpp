// Denoising diffusion: destroy a shape with noise a little at a time, then make new samples by undoing it.
//
// Forward, each step shrinks every point slightly and adds Gaussian noise, until the shape is a blob.
// Backward, generation starts from fresh noise and steps back; each step needs the score, the direction in
// which the noised data are more likely. A real model learns the score with a network. Here the data are a
// few known points, so the noised data are exactly a mixture of Gaussians and its score is computed in closed
// form: no network is trained.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Points = std::vector<std::pair<double, double>>;

// Newton's method for the square root, written out so every language rounds the same way.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int k = 0; k < 60; k++) guess = 0.5 * (guess + x / guess);
  return guess;
}

// How much noise each step adds. beta[t] rises in a straight line; signal[t] is what is left of the data.
struct Schedule {
  int steps;
  std::vector<double> beta{0.0};    // index 0 is the clean data: no noise yet
  std::vector<double> signal{1.0};  // the product of (1 - beta) so far, usually written alpha-bar

  Schedule(int count, double first, double last) : steps(count) {
    for (int t = 1; t <= steps; t++) {
      const double b = steps == 1 ? first : first + (last - first) * (t - 1) / (steps - 1);
      beta.push_back(b);
      signal.push_back(signal.back() * (1.0 - b));
    }
  }
};

// One forward step: keep sqrt(1 - beta) of the point and add noise of variance beta.
std::pair<double, double> noise_step(double x, double y, double beta, Prng& prng) {
  const double keep = square_root(1.0 - beta);
  const double spread = square_root(beta);
  const double noise_x = prng.next_gaussian();
  const double noise_y = prng.next_gaussian();
  return {keep * x + spread * noise_x, keep * y + spread * noise_y};
}

// The exact score of the noised data at (x, y): the slope of the log of their density.
// After noising, data point d is a Gaussian centred on sqrt(signal) * d with variance 1 - signal. The score
// of that mixture points from (x, y) towards a weighted average of the centres, nearer ones weighing more.
std::pair<double, double> score(double x, double y, const Points& data, double signal) {
  const double scale = square_root(signal);
  const double variance = 1.0 - signal;
  std::vector<double> exponents;
  for (const auto& d : data) {
    const double dx = x - scale * d.first;
    const double dy = y - scale * d.second;
    exponents.push_back(-(dx * dx + dy * dy) / (2.0 * variance));
  }
  double top = exponents[0];
  for (double e : exponents) top = std::max(top, e);
  double total = 0.0;
  double mean_x = 0.0;
  double mean_y = 0.0;
  for (std::size_t k = 0; k < data.size(); k++) {
    const double weight = fmath::exp(exponents[k] - top);
    total += weight;
    mean_x += weight * scale * data[k].first;
    mean_y += weight * scale * data[k].second;
  }
  return {(mean_x / total - x) / variance, (mean_y / total - y) / variance};
}

// One backward step from level t to t - 1: move along the score, undo the shrinking, add a little noise back.
std::pair<double, double> denoise_step(double x, double y, const Points& data, const Schedule& schedule, int t,
                                       Prng& prng) {
  const double beta = schedule.beta[static_cast<std::size_t>(t)];
  const std::pair<double, double> s = score(x, y, data, schedule.signal[static_cast<std::size_t>(t)]);
  const double grow = square_root(1.0 - beta);
  const double mean_x = (x + beta * s.first) / grow;
  const double mean_y = (y + beta * s.second) / grow;
  if (t == 1) return {mean_x, mean_y};  // the last step adds no noise
  const double spread = square_root(beta);
  const double noise_x = prng.next_gaussian();
  const double noise_y = prng.next_gaussian();
  return {mean_x + spread * noise_x, mean_y + spread * noise_y};
}

// The mean squared distance from each point to the nearest data point, shrunk as that noise level shrinks it.
// At level 0 this is the distance to the data themselves: 0 when every point sits on the shape.
double distance_to_data(const Points& cloud, const Points& data, double signal) {
  const double scale = square_root(signal);
  double total = 0.0;
  for (const auto& p : cloud) {
    double best = -1.0;
    for (const auto& d : data) {
      const double dx = p.first - scale * d.first;
      const double dy = p.second - scale * d.second;
      const double square = dx * dx + dy * dy;
      if (best < 0.0 || square < best) best = square;
    }
    total += best;
  }
  return total / static_cast<double>(cloud.size());
}

void show(TracedPlane& plane, const std::vector<int>& points, const Points& cloud) {
  for (std::size_t i = 0; i < points.size(); i++) plane.move(points[i], cloud[i].first, cloud[i].second);
}

void run(const Json& input, Tracer& t) {
  Points data;
  for (const Json& d : input["data"].as_array()) data.emplace_back(d[0].as_double(), d[1].as_double());
  const int steps = static_cast<int>(input["steps"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const Schedule schedule(steps, input["beta_first"].as_double(), input["beta_last"].as_double());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  t.legend("target", "Data");
  t.legend("active", "Sample");

  // Forward: the data themselves are noised, step by step.
  TracedPlane noising = t.plane("noising", input["plane"]);
  TracedPlot chart = t.plot("distance", {"noising", "sampling"}, "noise level", "squared distance to the nearest data point");
  Points cloud = data;
  std::vector<int> points;
  for (const auto& p : cloud) points.push_back(noising.add(p.first, p.second));
  noising.mark_all(points, "target");
  t.set("noise level", 0);
  chart.add("noising", 0, 0.0);
  for (int level = 1; level <= steps; level++) {
    const std::size_t at = static_cast<std::size_t>(level);
    for (auto& p : cloud) p = noise_step(p.first, p.second, schedule.beta[at], prng);
    if (level % every == 0 || level == steps) {
      t.set("noise level", level);
      t.set("signal left", schedule.signal[at]);
      show(noising, points, cloud);
      chart.add("noising", level, distance_to_data(cloud, data, schedule.signal[at]));
    }
  }
  t.note("The shape is gone: what is left is almost pure noise, whatever the data were");

  // Backward: start from fresh noise and step back with the score of the noised data.
  TracedPlane sampling = t.plane("sampling", input["plane"]);
  std::vector<int> shape;
  for (const auto& d : data) shape.push_back(sampling.add(d.first, d.second, std::nullopt, "diamond"));
  sampling.mark_all(shape, "target");
  const int count = static_cast<int>(input["samples"].as_int());
  Points drawn;
  for (int i = 0; i < count; i++) {
    const double x = prng.next_gaussian();
    const double y = prng.next_gaussian();
    drawn.emplace_back(x, y);
  }
  std::vector<int> samples;
  for (const auto& p : drawn) samples.push_back(sampling.add(p.first, p.second));
  sampling.mark_all(samples, "active");
  const std::size_t last = static_cast<std::size_t>(steps);
  t.set("noise level", steps);
  t.set("signal left", schedule.signal[last]);
  chart.add("sampling", steps, distance_to_data(drawn, data, schedule.signal[last]));
  for (int level = steps; level >= 1; level--) {
    for (auto& p : drawn) p = denoise_step(p.first, p.second, data, schedule, level, prng);
    if ((level - 1) % every == 0) {
      const std::size_t at = static_cast<std::size_t>(level - 1);
      t.set("noise level", level - 1);
      t.set("signal left", schedule.signal[at]);
      show(sampling, samples, drawn);
      chart.add("sampling", level - 1, distance_to_data(drawn, data, schedule.signal[at]));
    }
  }
  const double off = distance_to_data(drawn, data, 1.0);
  t.set("distance to the data", off);
  if (off < 0.01) {
    t.note("Every sample has landed on the shape, at or right beside a data point: the exact score of a small data set can only give that data back");
  } else {
    t.note("The steps were too coarse: the samples stop short of the shape, between the data points");
  }
}

ALGOVIZ_TOPIC("machine-learning/diffusion-model", run)

}  // namespace
