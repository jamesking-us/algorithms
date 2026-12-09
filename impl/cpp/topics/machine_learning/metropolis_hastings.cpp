// Metropolis-Hastings: draw samples from a distribution known only up to a constant, by a random walk that accepts or rejects each step.
//
// From the current point x, propose a point x' a random step away. If the target density is higher there,
// move. If it is lower, move only with probability density(x') / density(x), and otherwise stay at x and count
// x again. The constant that would make the density integrate to 1 cancels in that ratio, so it is never
// needed. In the long run the walk spends time in each region in proportion to the density there, so a
// histogram of the points it visits takes the target's shape.
#include <algorithm>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Bump {
  double centre;
  double width;
  double height;
};

// The target, up to a constant: a sum of bell curves, each given as [centre, width, height].
double density(const std::vector<Bump>& bumps, double x) {
  double total = 0.0;
  for (const Bump& bump : bumps) {
    const double d = (x - bump.centre) / bump.width;
    total += bump.height * fmath::exp(-0.5 * d * d);
  }
  return total;
}

// The histogram bar that x falls in, or -1 if it is off the chart.
int bin_of(const TracedPlane& plane, int bins, double x) {
  if (x < plane.x_min() || x >= plane.x_max()) return -1;
  return std::min(static_cast<int>((x - plane.x_min()) / (plane.x_max() - plane.x_min()) * bins), bins - 1);
}

// Run the chain for `steps` steps. The first `shown` are drawn one by one, then a summary every `every` steps.
void sample(const std::vector<Bump>& bumps, TracedPlane& plane, TracedArray& histogram, TracedPlot& chart, Tracer& t,
            double start, double step_size, int steps, int shown, int every, Prng& prng) {
  const int bins = histogram.size();
  std::vector<int> counts(static_cast<std::size_t>(bins), 0);
  double x = start;
  double p = density(bumps, x);
  const int current = plane.add(x, p, "x", "diamond");
  const int proposal = plane.add(x, p, "proposal");
  bool flagged = false;  // whether the proposal is drawn as rejected
  int accepted = 0;
  for (int k = 1; k <= steps; k++) {
    // Propose: a random step from a bell curve centred on x, as likely in one direction as the other.
    const double candidate = x + prng.next_gaussian() * step_size;
    const double q = density(bumps, candidate);
    if (flagged) {
      plane.mark(proposal, "idle");
      flagged = false;
    }
    plane.move(proposal, candidate, q);
    // Accept if q >= p, and otherwise with probability q / p: written u * p < q, it needs no division.
    const double u = prng.next_double();
    if (u * p < q) {
      x = candidate;
      p = q;
      accepted++;
      plane.move(current, x, p);
    } else {
      plane.mark(proposal, "rejected");
      flagged = true;
    }
    // Either way the chain is now at x, and x is counted once more.
    const int b = bin_of(plane, bins, x);
    if (b >= 0) {
      counts[b]++;
      if (k <= shown) histogram.set(b, counts[b]);
    }
    if (k == shown) {
      plane.remove(proposal);
      t.note("From here on the chain runs unseen; the histogram is redrawn every few steps");
    }
    if (k >= shown && (k % every == 0 || k == shown || k == steps)) {
      t.resume();
      for (int i = 0; i < bins; i++) {
        if (histogram.peek(i) != counts[i]) histogram.set(i, counts[i]);
      }
      if (k > shown) plane.move(current, x, p);
      t.set("step", k);
      t.set("accepted %", accepted * 100 / k);
      chart.add("acceptance", k, static_cast<double>(accepted) / k);
    }
    if (k >= shown) t.pause();  // the chain goes on, but its steps are no longer recorded
  }
  t.resume();
}

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Rejected proposal");
  TracedPlane plane = t.plane("target", input["plane"]);
  std::vector<Bump> bumps;
  for (const Json& bump : input["bumps"].as_array()) bumps.push_back({bump[0].as_double(), bump[1].as_double(), bump[2].as_double()});
  // Draw the target density as a curve.
  std::vector<std::pair<double, double>> curve;
  for (int i = 0; i < 61; i++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * i / 60;
    curve.emplace_back(x, density(bumps, x));
  }
  plane.path("density", curve);
  TracedArray histogram = t.array("histogram", std::vector<int>(static_cast<std::size_t>(input["bins"].as_int()), 0));
  TracedPlot chart = t.plot("acceptance", {"acceptance"}, "step", "fraction accepted");
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  sample(bumps, plane, histogram, chart, t, input["start"].as_double(), input["step_size"].as_double(),
         static_cast<int>(input["steps"].as_int()), static_cast<int>(input["shown"].as_int()),
         static_cast<int>(input["every"].as_int()), prng);
}

ALGOVIZ_TOPIC("machine-learning/metropolis-hastings", run)

}  // namespace
