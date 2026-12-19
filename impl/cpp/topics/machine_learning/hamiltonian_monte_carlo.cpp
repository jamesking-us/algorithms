// Hamiltonian Monte Carlo: draw samples from a density by sliding across it like a frictionless puck.
//
// The density p(q) becomes a landscape of height U(q) = -log p(q). Each step gives the puck a random push (a momentum
// drawn from a normal distribution), follows its motion for L leapfrog steps of size eps, and accepts the end point
// with probability exp(H_start - H_end), where H = U(q) + |momentum|^2 / 2 is the total energy. Exact motion keeps H
// fixed, so almost every proposal is accepted however far it travels; the leapfrog's error decides the rest. A
// random-walk Metropolis-Hastings chain runs on the same density for comparison.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Path = std::vector<std::pair<double, double>>;

// -log of an unnormalised density on the plane, and its gradient.
struct Target {
  bool banana;
  double rho, bend, width;

  explicit Target(const Json& spec)
      : banana(spec["kind"].as_string() == "banana"),
        rho(banana ? 0.0 : spec["rho"].as_double()),
        bend(banana ? spec["bend"].as_double() : 0.0),
        width(banana ? spec["width"].as_double() : 1.0) {}

  // U(x, y). A correlated normal: (x² - 2ρxy + y²) / (2(1 - ρ²)). A banana: x²/2 + (y - b(x² - 1))² / (2w²).
  double energy(double x, double y) const {
    if (banana) {
      const double bent = y - bend * (x * x - 1.0);
      return x * x / 2.0 + bent * bent / (2.0 * width * width);
    }
    return (x * x - 2.0 * rho * x * y + y * y) / (2.0 * (1.0 - rho * rho));
  }

  std::pair<double, double> gradient(double x, double y) const {
    if (banana) {
      const double bent = (y - bend * (x * x - 1.0)) / (width * width);
      return {x - 2.0 * bend * x * bent, bent};
    }
    const double scale = 1.0 - rho * rho;
    return {(x - rho * y) / scale, (y - rho * x) / scale};
  }

  double density(double x, double y) const { return fmath::exp(-energy(x, y)); }
};

// A half step of momentum, then alternating full steps of position and momentum, then a last half step.
// Returns the positions visited; px and py end as the final momentum.
Path leapfrog(const Target& target, double x, double y, double& px, double& py, double eps, int steps) {
  Path path = {{x, y}};
  auto slope = target.gradient(x, y);
  px -= eps / 2.0 * slope.first;
  py -= eps / 2.0 * slope.second;
  for (int step = 0; step < steps; step++) {
    x += eps * px;
    y += eps * py;
    path.emplace_back(x, y);
    slope = target.gradient(x, y);
    if (step < steps - 1) {
      px -= eps * slope.first;
      py -= eps * slope.second;
    }
  }
  px -= eps / 2.0 * slope.first;
  py -= eps / 2.0 * slope.second;
  return path;
}

// Accept with probability min(1, exp(log_ratio)). A uniform number is drawn every time, accepted or not.
bool accepted(Prng& prng, double log_ratio) {
  const double u = prng.next_double();
  return log_ratio >= 0.0 || u < fmath::exp(log_ratio);
}

// Newton's method for the square root: the same steps in every language.
double square_root(double x) {
  if (x <= 0.0) return 0.0;
  double guess = x > 1.0 ? x : 1.0;
  for (int n = 0; n < 80; n++) {
    const double better = 0.5 * (guess + x / guess);
    if (better >= guess) break;
    guess = better;
  }
  return guess;
}

// The average distance from one sample to the next; a rejection counts as a jump of zero.
double mean_jump(const std::vector<double>& xs, const std::vector<double>& ys) {
  double total = 0.0;
  for (std::size_t k = 1; k < xs.size(); k++) {
    const double dx = xs[k] - xs[k - 1];
    const double dy = ys[k] - ys[k - 1];
    total += square_root(dx * dx + dy * dy);
  }
  return total / static_cast<double>(xs.size() - 1);
}

// The correlation between each sample's x and the next one's: near 1 means the chain barely moves.
double lag_one(const std::vector<double>& values) {
  double mean = 0.0;
  for (double v : values) mean += v;
  mean /= static_cast<double>(values.size());
  double top = 0.0;
  double bottom = 0.0;
  for (std::size_t k = 0; k < values.size(); k++) {
    bottom += (values[k] - mean) * (values[k] - mean);
    if (k > 0) top += (values[k] - mean) * (values[k - 1] - mean);
  }
  return bottom > 0.0 ? top / bottom : 1.0;
}

// A non-negative number as text with one decimal, the same in every language.
std::string one_place(double x) {
  const int tenths = static_cast<int>(x * 10.0 + 0.5);
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Target target(input["target"]);
  const double eps = input["eps"].as_double();
  const int steps = static_cast<int>(input["steps"].as_int());
  const double walk = input["walk"].as_double();
  const int samples = static_cast<int>(input["samples"].as_int());
  t.legend("path", "Accepted trajectory");
  t.legend("rejected", "Rejected trajectory");

  TracedPlane plane = t.plane("target density", input["plane"]);
  plane.set_field(31, 31, [&](double x, double y) { return target.density(x, y); });
  TracedPlot chart = t.plot("x of each sample", {"HMC", "random walk"}, "sample", "x");
  const double start_x = input["start"][0].as_double();
  const double start_y = input["start"][1].as_double();
  std::vector<double> hx = {start_x};
  std::vector<double> hy = {start_y};
  std::vector<double> wx = {start_x};
  std::vector<double> wy = {start_y};
  const int first = plane.add(start_x, start_y);
  plane.group(first, 0);
  int hmc_accepted = 0;
  int walk_accepted = 0;
  double worst = 0.0;
  t.set("step size", eps);
  t.set("leapfrog steps", steps);
  for (int n = 1; n <= samples; n++) {
    // HMC: a random push, a simulated slide, then accept or reject the end of the slide.
    double x = hx.back();
    double y = hy.back();
    double px = prng.next_gaussian();
    double py = prng.next_gaussian();
    const double start = target.energy(x, y) + (px * px + py * py) / 2.0;
    const Path path = leapfrog(target, x, y, px, py, eps, steps);
    const double end_x = path.back().first;
    const double end_y = path.back().second;
    const double end = target.energy(end_x, end_y) + (px * px + py * py) / 2.0;
    const double error = end - start;
    t.set("energy error", error);
    if ((error >= 0.0 ? error : -error) > (worst >= 0.0 ? worst : -worst)) worst = error;
    if (accepted(prng, start - end)) {
      plane.path("trajectory", path, false, "path");
      const int point = plane.add(end_x, end_y);
      plane.group(point, 0);
      hx.push_back(end_x);
      hy.push_back(end_y);
      hmc_accepted++;
    } else {
      plane.path("trajectory", path, false, "rejected");
      hx.push_back(x);
      hy.push_back(y);
    }
    chart.add("HMC", n, hx.back());

    // Random-walk Metropolis-Hastings: a small random step, kept with probability p(new) / p(old).
    x = wx.back();
    y = wy.back();
    const double dx = prng.next_gaussian();
    const double dy = prng.next_gaussian();
    const double new_x = x + walk * dx;
    const double new_y = y + walk * dy;
    if (accepted(prng, target.energy(x, y) - target.energy(new_x, new_y))) {
      const int point = plane.add(new_x, new_y, std::nullopt, "diamond");
      plane.group(point, 1);
      wx.push_back(new_x);
      wy.push_back(new_y);
      walk_accepted++;
    } else {
      wx.push_back(x);
      wy.push_back(y);
    }
    chart.add("random walk", n, wx.back());
  }

  TracedGrid table = t.table("chains", {"HMC", "random walk"}, {"accepted %", "mean jump", "lag-1 correlation of x"});
  table.set(0, 0, 100 * hmc_accepted / samples);
  table.set(1, 0, 100 * walk_accepted / samples);
  const double hmc_jump = mean_jump(hx, hy);
  const double walk_jump = mean_jump(wx, wy);
  table.set_real(0, 1, hmc_jump);
  table.set_real(1, 1, walk_jump);
  table.set_real(0, 2, lag_one(hx));
  table.set_real(1, 2, lag_one(wx));
  t.set("largest energy error", worst);
  if (hmc_accepted * 2 < samples) {
    t.note("Only " + std::to_string(hmc_accepted) + " of " + std::to_string(samples) +
           " trajectories accepted: with steps this large the leapfrog does not keep the energy, the error grows, "
           "and exp(H_start - H_end) is tiny");
  } else if (walk_jump == 0.0) {
    t.note("Every random-walk proposal was rejected: that chain never left its starting point");
  } else if (hmc_jump > 2.0 * walk_jump) {
    t.note("Each HMC sample costs " + std::to_string(steps) + " gradient evaluations but moves on average " +
           one_place(hmc_jump / walk_jump) + " times as far as a random-walk step");
  } else {
    t.note("With L = " + std::to_string(steps) +
           " the slide is too short to go anywhere: HMC moves barely further than the random walk, and its samples "
           "stay strongly correlated");
  }
}

ALGOVIZ_TOPIC("machine-learning/hamiltonian-monte-carlo", run)

}  // namespace
