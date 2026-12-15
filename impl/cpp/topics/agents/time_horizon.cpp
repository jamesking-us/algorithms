// Time horizon: every task has a length (how long it takes a skilled person, in minutes) and an outcome
// (the system passed or failed). Fit a logistic curve of success against the logarithm of the length by
// gradient descent, and read off the length at which the curve crosses 50 percent: the system's 50% time
// horizon.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr double LN2 = 0.6931471805599453;
constexpr int EPOCHS = 300;
constexpr double RATE = 0.5;
const char* const STATE[] = {"target", "frontier"};  // how the first and the second system's curves are drawn

struct Fit {
  double centre;
  double bias;
  double slope;
};

// The length on a log scale: log2 of the minutes, so one unit is a doubling.
double doublings(double minutes) { return fmath::log(minutes) / LN2; }

// The average of -log(probability the curve gave to what happened).
double log_loss(const std::vector<double>& xs, const std::vector<int>& passed, double centre, double bias,
                double slope) {
  double total = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    const double z = bias + slope * (xs[i] - centre);
    const double margin = passed[i] == 1 ? z : -z;
    total += fmath::log(1.0 + fmath::exp(-margin));
  }
  return total / static_cast<double>(xs.size());
}

// The fitted probability of success, sampled across the plane.
std::vector<std::pair<double, double>> curve(const TracedPlane& plane, double centre, double bias, double slope) {
  std::vector<std::pair<double, double>> points;
  for (int k = 0; k < 33; k++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * k / 32;
    points.push_back({x, fmath::sigmoid(bias + slope * (x - centre))});
  }
  return points;
}

// Gradient descent on the log loss of p(pass) = sigmoid(bias + slope * (x - centre)), where x is the log
// length and centre is the mean of the xs. Return centre, bias and slope.
Fit fit(const std::string& name, const std::string& state, const std::vector<double>& xs,
        const std::vector<int>& passed, TracedPlane& plane, TracedPlot& chart) {
  const int n = static_cast<int>(xs.size());
  double centre = 0.0;
  for (const double x : xs) centre += x;
  centre /= n;
  double bias = 0.0;
  double slope = 0.0;
  chart.add(name, 0, log_loss(xs, passed, centre, bias, slope));
  for (int epoch = 1; epoch <= EPOCHS; epoch++) {
    double grad_bias = 0.0;
    double grad_slope = 0.0;
    for (std::size_t i = 0; i < xs.size(); i++) {
      const double error = fmath::sigmoid(bias + slope * (xs[i] - centre)) - passed[i];
      grad_bias += error;
      grad_slope += error * (xs[i] - centre);
    }
    bias -= RATE * grad_bias / n;
    slope -= RATE * grad_slope / n;
    if (epoch <= 10 || epoch % 10 == 0) {  // every early step, then every tenth
      plane.path(name, curve(plane, centre, bias, slope), false, state);
      chart.add(name, epoch, log_loss(xs, passed, centre, bias, slope));
    }
  }
  return {centre, bias, slope};
}

// The log length at which the fitted curve crosses one half, or nothing if success does not fall with
// length.
std::optional<double> horizon(double centre, double bias, double slope) {
  if (slope >= 0.0) return std::nullopt;
  return centre - bias / slope;
}

void run(const Json& input, Tracer& t) {
  TracedPlane plane = t.plane("tasks", input["plane"]);
  plane.path("50%", {{plane.x_min(), 0.5}, {plane.x_max(), 0.5}});
  const Json& systems = input["systems"];
  std::vector<std::string> names;
  for (const Json& system : systems.as_array()) names.push_back(system["name"].as_string());
  TracedPlot chart = t.plot("log loss", names, "epoch", "log loss");
  for (int s = 0; s < static_cast<int>(names.size()); s++) {
    const std::string& name = names[static_cast<std::size_t>(s)];
    t.legend(STATE[s], name);
    std::vector<double> xs;
    std::vector<int> passed;
    for (const Json& task : systems[s]["tasks"].as_array()) {
      const double x = doublings(static_cast<double>(task[0].as_int()));
      const int outcome = static_cast<int>(task[1].as_int());
      // Passes sit along the top and fails along the bottom; the second system a little inside.
      const int point = plane.add(x, outcome == 1 ? 1.0 - 0.06 * s : 0.06 * s);
      plane.mark(point, STATE[s]);
      xs.push_back(x);
      passed.push_back(outcome);
    }
    const Fit model = fit(name, STATE[s], xs, passed, plane, chart);
    const std::optional<double> crossing = horizon(model.centre, model.bias, model.slope);
    double shortest = xs[0];
    double longest = xs[0];
    for (const double x : xs) {
      if (x < shortest) shortest = x;
      if (x > longest) longest = x;
    }
    if (!crossing || *crossing > longest + 6.0 || *crossing < shortest - 6.0) {
      t.note(name + ": the fitted curve does not cross 50% anywhere near these task lengths, so they give no "
                    "horizon");
      continue;
    }
    const int minutes = static_cast<int>(fmath::exp(*crossing * LN2) + 0.5);
    if (plane.x_min() <= *crossing && *crossing <= plane.x_max()) {
      const int marker = plane.add(*crossing, 0.5, name + ": " + std::to_string(minutes) + " min", "diamond");
      plane.mark(marker, STATE[s]);
    }
    t.set("horizon of " + name + " (minutes)", minutes);
    const std::string found = name + ": the curve crosses 50% at about " + std::to_string(minutes) + " minutes, ";
    if (*crossing > longest) {
      t.note(found + "beyond the longest task tried. That is an extrapolation: the suite needs longer tasks to "
                     "pin it down");
    } else if (*crossing < shortest) {
      t.note(found + "below the shortest task tried. That is an extrapolation: the suite needs shorter tasks "
                     "to pin it down");
    } else {
      t.note(found + "its 50% time horizon");
    }
  }
}

ALGOVIZ_TOPIC("agents/time-horizon", run)

}  // namespace
