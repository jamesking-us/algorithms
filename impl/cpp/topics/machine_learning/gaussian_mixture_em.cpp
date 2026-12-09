// Gaussian mixture by expectation-maximisation: share each point among bell curves, then refit each curve to its share.
#include <algorithm>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The colour of group k on the plane is the colour of state COLOURS[k], so a curve can match its points.
const char* const COLOURS[] = {"tree", "active", "done", "pivot"};
const int SAMPLES = 51;

using Line = std::vector<std::pair<double, double>>;
using Table = std::vector<std::vector<double>>;

const double LOG_TWO_PI = fmath::log(2.0 * fmath::PI);

// A weighted sum of one-dimensional normal distributions.
struct Mixture {
  std::vector<double> means;
  std::vector<double> variances;
  std::vector<double> weights;

  // log(weight_k · N(x | mean_k, variance_k)): the log of component k's share of the density at x.
  double log_part(int k, double x) const {
    const double gap = x - means[k];
    return fmath::log(weights[k]) - 0.5 * LOG_TWO_PI - 0.5 * fmath::log(variances[k]) - gap * gap / (2.0 * variances[k]);
  }

  double part(int k, double x) const { return fmath::exp(log_part(k, x)); }

  int count() const { return static_cast<int>(means.size()); }
};

// Component k's weighted density, sampled across the plane. With k = -1, the whole mixture.
Line curve(const TracedPlane& plane, const Mixture& mixture, int k) {
  Line line;
  for (int s = 0; s < SAMPLES; s++) {
    const double x = plane.x_min() + (plane.x_max() - plane.x_min()) * s / (SAMPLES - 1);
    double y = 0.0;
    if (k >= 0) {
      y = mixture.part(k, x);
    } else {
      for (int j = 0; j < mixture.count(); j++) y += mixture.part(j, x);
    }
    line.emplace_back(x, y);
  }
  return line;
}

// E step: each component's responsibility for each point, and the log-likelihood of the data.
//
// The responsibility of component k for point i is its share of the density at x_i. The
// shares are worked out from logarithms, shifted by the largest, so that none underflows.
std::pair<Table, double> expectation(const std::vector<double>& xs, const Mixture& mixture, TracedGrid& shares) {
  const int count = mixture.count();
  Table resp(static_cast<std::size_t>(count), std::vector<double>(xs.size(), 0.0));
  double log_likelihood = 0.0;
  for (std::size_t i = 0; i < xs.size(); i++) {
    std::vector<double> logs;
    for (int k = 0; k < count; k++) logs.push_back(mixture.log_part(k, xs[i]));
    const double top = *std::max_element(logs.begin(), logs.end());
    double total = 0.0;
    for (int k = 0; k < count; k++) {
      resp[k][i] = fmath::exp(logs[k] - top);
      total += resp[k][i];
    }
    for (int k = 0; k < count; k++) {
      resp[k][i] /= total;
      shares.set_real(k, static_cast<int>(i), resp[k][i]);
    }
    log_likelihood += top + fmath::log(total);
  }
  return {resp, log_likelihood};
}

// M step: refit every component to the points, each point counted by the component's responsibility for it.
void maximisation(const std::vector<double>& xs, const Table& resp, Mixture& mixture, double floor) {
  for (int k = 0; k < mixture.count(); k++) {
    double amount = 0.0;
    double weighted_sum = 0.0;
    for (std::size_t i = 0; i < xs.size(); i++) {
      amount += resp[k][i];
      weighted_sum += resp[k][i] * xs[i];
    }
    if (amount < 1e-12) continue;  // a component that explains nothing keeps its old parameters
    const double mean = weighted_sum / amount;
    double spread = 0.0;
    for (std::size_t i = 0; i < xs.size(); i++) {
      const double gap = xs[i] - mean;
      spread += resp[k][i] * gap * gap;
    }
    mixture.means[k] = mean;
    // A component that shrinks onto one point would have zero variance and infinite density.
    mixture.variances[k] = std::max(spread / amount, floor);
    mixture.weights[k] = amount / static_cast<double>(xs.size());
  }
}

// Alternate the two steps until the log-likelihood stops rising. Return the last log-likelihood.
//
// The first `detailed` iterations show every responsibility; after that only the curves and
// the parameters are shown, and the responsibilities once more at the end.
double em(TracedPlane& plane, TracedGrid& shares, TracedGrid& parameters, TracedPlot& chart, Tracer& t,
          const std::vector<int>& points, Mixture& mixture, double floor, int iterations, double tolerance,
          int detailed) {
  std::vector<double> xs;
  for (int p : points) xs.push_back(plane.x(p));
  const int count = mixture.count();
  std::vector<int> centres;
  for (int k = 0; k < count; k++) {
    plane.path("component " + std::to_string(k + 1), curve(plane, mixture, k), false, std::string(COLOURS[k]));
    const double height = mixture.part(k, mixture.means[k]);
    centres.push_back(plane.add(mixture.means[k], height, "mean " + std::to_string(k + 1), "diamond"));
    plane.group(centres[k], k);
  }
  plane.path("mixture", curve(plane, mixture, -1), false, std::string("frontier"));
  std::vector<int> owner(xs.size(), -1);
  double previous = 0.0;
  double log_likelihood = 0.0;
  Table resp;
  bool skipped = false;
  for (int iteration = 1; iteration <= iterations; iteration++) {
    t.set("iteration", iteration);
    if (iteration == detailed + 1) {
      t.note("Skipping ahead: from here on the responsibilities are worked out without being shown");
    }
    if (iteration > detailed) {
      skipped = true;
      t.pause();
    }
    std::tie(resp, log_likelihood) = expectation(xs, mixture, shares);
    t.resume();
    // Colour each point by the component most responsible for it.
    for (std::size_t i = 0; i < xs.size(); i++) {
      int best = 0;
      for (int k = 1; k < count; k++) {
        if (resp[k][i] > resp[best][i]) best = k;
      }
      if (best != owner[i]) {
        owner[i] = best;
        plane.group(points[i], best);
      }
    }
    chart.add("log-likelihood", iteration - 1, log_likelihood);
    if (iteration > 1 && log_likelihood - previous < tolerance) {
      t.note("The log-likelihood rose by less than the tolerance: converged");
      break;
    }
    previous = log_likelihood;

    maximisation(xs, resp, mixture, floor);
    for (int k = 0; k < count; k++) {
      parameters.set_real(0, k, mixture.means[k]);
      parameters.set_real(1, k, mixture.variances[k]);
      parameters.set_real(2, k, mixture.weights[k]);
      plane.path("component " + std::to_string(k + 1), curve(plane, mixture, k), false, std::string(COLOURS[k]));
      const double height = mixture.part(k, mixture.means[k]);
      plane.move(centres[k], mixture.means[k], height);
    }
    plane.path("mixture", curve(plane, mixture, -1), false, std::string("frontier"));
  }
  if (skipped) {
    for (std::size_t i = 0; i < xs.size(); i++) {
      for (int k = 0; k < count; k++) shares.set_real(k, static_cast<int>(i), resp[k][i]);
    }
  }
  return log_likelihood;
}

void run(const Json& input, Tracer& t) {
  Mixture mixture;
  for (const Json& mean : input["means"].as_array()) mixture.means.push_back(mean.as_double());
  const int count = mixture.count();
  for (int k = 0; k < count; k++) t.legend(COLOURS[k], "Component " + std::to_string(k + 1));
  t.legend("frontier", "Mixture");
  TracedPlane plane = t.plane("data", input["plane"]);
  std::vector<int> points;
  for (const Json& x : input["points"].as_array()) points.push_back(plane.add(x.as_double(), 0.0));
  std::vector<std::string> names;
  for (int k = 0; k < count; k++) names.push_back(std::to_string(k + 1));
  std::vector<std::string> columns;
  for (std::size_t i = 0; i < points.size(); i++) columns.push_back(std::to_string(i + 1));
  TracedGrid shares = t.table("responsibility", names, columns);
  TracedGrid parameters = t.table("parameters", {"mean", "variance", "weight"}, names);
  mixture.variances.assign(static_cast<std::size_t>(count), input["variance"].as_double());
  mixture.weights.assign(static_cast<std::size_t>(count), 1.0 / count);
  for (int k = 0; k < count; k++) {
    parameters.set_real(0, k, mixture.means[k]);
    parameters.set_real(1, k, mixture.variances[k]);
    parameters.set_real(2, k, mixture.weights[k]);
  }
  TracedPlot chart = t.plot("likelihood", {"log-likelihood"}, "iteration", "log-likelihood");
  em(plane, shares, parameters, chart, t, points, mixture, input["min_variance"].as_double(),
     static_cast<int>(input["iterations"].as_int()), input["tolerance"].as_double(),
     static_cast<int>(input["detailed"].as_int()));
}

ALGOVIZ_TOPIC("machine-learning/gaussian-mixture-em", run)

}  // namespace
