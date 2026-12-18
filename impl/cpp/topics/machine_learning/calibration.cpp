// Calibration: does a classifier that says "90% sure" turn out right 90% of the time?
//
// The predictions are sorted into bins by confidence, and each bin's mean confidence is compared with the
// share of its predictions that were right: the reliability diagram. The expected calibration error (ECE)
// is the average gap. Temperature scaling then divides every score by one number T, chosen to minimise the
// negative log-likelihood, and the diagram is drawn again. The predictions are made up by a stated rule.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const double GOLDEN = 0.6180339887498949;  // (sqrt(5) - 1) / 2

struct Predictions {
  std::vector<double> scores;
  std::vector<bool> right;
};

// The stand-in classifier. Each prediction has a true margin m: it is right with probability sigmoid(m).
// What the classifier reports is a distorted score: m times a factor ("scale"), or m * m / pivot ("twist"),
// which is too small below the pivot and too large above it.
Predictions make_predictions(Prng& prng, int count, double max_margin, const Json& rule) {
  Predictions made;
  const bool scale = rule["kind"].as_string() == "scale";
  for (int k = 0; k < count; k++) {
    const double margin = max_margin * prng.next_double();
    const double chance = prng.next_double();
    made.right.push_back(chance < fmath::sigmoid(margin));
    if (scale) {
      made.scores.push_back(margin * rule["factor"].as_double());
    } else {
      made.scores.push_back(margin * margin / rule["pivot"].as_double());
    }
  }
  return made;
}

// log(sigmoid(x)), arranged so that neither tail overflows.
double log_sigmoid(double x) {
  if (x >= 0.0) return -fmath::log(1.0 + fmath::exp(-x));
  return x - fmath::log(1.0 + fmath::exp(x));
}

// The mean of -log(probability given to what actually happened), with every score divided by T.
double negative_log_likelihood(const Predictions& made, double temperature) {
  double total = 0.0;
  for (std::size_t k = 0; k < made.scores.size(); k++) {
    const double scaled = made.scores[k] / temperature;
    total -= made.right[k] ? log_sigmoid(scaled) : log_sigmoid(-scaled);
  }
  return total / static_cast<double>(made.scores.size());
}

// Predictions grouped by confidence, in equal slices of the range from 0.5 to 1.
struct Bins {
  std::vector<int> count;
  std::vector<double> confidence;  // the sum of the confidences in the bin
  std::vector<int> right;
  int total;

  Bins(const Predictions& made, double temperature, int bins)
      : count(static_cast<std::size_t>(bins), 0),
        confidence(static_cast<std::size_t>(bins), 0.0),
        right(static_cast<std::size_t>(bins), 0),
        total(static_cast<int>(made.scores.size())) {
    for (std::size_t k = 0; k < made.scores.size(); k++) {
      const double c = fmath::sigmoid(made.scores[k] / temperature);
      const std::size_t b = static_cast<std::size_t>(std::min(bins - 1, static_cast<int>((c - 0.5) * 2.0 * bins)));
      count[b]++;
      confidence[b] += c;
      if (made.right[k]) right[b]++;
    }
  }

  double mean_confidence(std::size_t b) const { return confidence[b] / count[b]; }

  double accuracy(std::size_t b) const { return static_cast<double>(right[b]) / count[b]; }

  // The gap between confidence and accuracy in each bin, weighted by the share of predictions in it.
  double expected_calibration_error() const {
    double sum = 0.0;
    for (std::size_t b = 0; b < count.size(); b++) {
      if (count[b] > 0) {
        const double gap = accuracy(b) - mean_confidence(b);
        sum += count[b] * (gap >= 0.0 ? gap : -gap);
      }
    }
    return sum / total;
  }
};

// A share between 0 and 1 as a whole percentage.
int percent(double x) { return static_cast<int>(x * 100.0 + 0.5); }

// Fill the table and draw one point per bin on the reliability diagram, joined by a line.
std::vector<int> show(const Bins& bins, TracedGrid& table, TracedPlane& diagram, const std::string& name,
                      const std::string& state) {
  std::vector<int> points;
  std::vector<std::pair<double, double>> line;
  for (std::size_t b = 0; b < bins.count.size(); b++) {
    const int row = static_cast<int>(b);
    table.set(row, 0, bins.count[b]);
    if (bins.count[b] == 0) {
      for (int column = 1; column < 4; column++) table.set_text(row, column, "-");
      continue;
    }
    const double confidence = bins.mean_confidence(b);
    const double accuracy = bins.accuracy(b);
    table.set(row, 1, percent(confidence));
    table.set(row, 2, percent(accuracy));
    table.set(row, 3, percent(accuracy) - percent(confidence));
    points.push_back(diagram.add(confidence, accuracy, std::nullopt, "diamond"));
    line.emplace_back(confidence, accuracy);
  }
  diagram.path(name, line, false, state);
  return points;
}

// Scan a grid of temperatures for the lowest loss, then close in on the minimum by golden-section search.
// The loss is convex in 1 / T, so it has a single valley in T and narrowing a bracket around it is safe.
double fit_temperature(const Predictions& made, double low, double high, int steps, TracedPlot& chart) {
  const double width = (high - low) / (steps - 1);
  double best = low;
  double best_loss = 0.0;
  for (int k = 0; k < steps; k++) {
    const double temperature = low + width * k;
    const double loss = negative_log_likelihood(made, temperature);
    chart.add("loss", temperature, loss);
    if (k == 0 || loss < best_loss) {
      best = temperature;
      best_loss = loss;
    }
  }
  double a = std::max(low, best - width);
  double b = std::min(high, best + width);
  double left = b - GOLDEN * (b - a);
  double right_side = a + GOLDEN * (b - a);
  double left_loss = negative_log_likelihood(made, left);
  double right_loss = negative_log_likelihood(made, right_side);
  while (b - a > 1e-4) {
    if (left_loss < right_loss) {
      b = right_side;
      right_side = left;
      right_loss = left_loss;
      left = b - GOLDEN * (b - a);
      left_loss = negative_log_likelihood(made, left);
    } else {
      a = left;
      left = right_side;
      left_loss = right_loss;
      right_side = a + GOLDEN * (b - a);
      right_loss = negative_log_likelihood(made, right_side);
    }
  }
  return (a + b) / 2.0;
}

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Predictions made = make_predictions(prng, static_cast<int>(input["count"].as_int()),
                                            input["max_margin"].as_double(), input["rule"]);
  const int count = static_cast<int>(input["bins"].as_int());
  std::vector<std::string> labels;
  for (int b = 0; b < count; b++) {
    labels.push_back(std::to_string(50 + 50 * b / count) + "-" + std::to_string(50 + 50 * (b + 1) / count) + "%");
  }
  t.legend("target", "Before scaling");
  t.legend("done", "After scaling");

  TracedPlane diagram = t.plane("reliability", input["plane"]);
  diagram.path("perfect calibration", {{0.5, 0.5}, {1.0, 1.0}});
  TracedGrid table = t.table("bins", labels, {"count", "confidence %", "accuracy %", "gap"});
  const Bins before(made, 1.0, count);
  const std::vector<int> points = show(before, table, diagram, "before", "target");
  const double error_before = before.expected_calibration_error();
  t.set("ECE before", error_before);
  t.set("loss before", negative_log_likelihood(made, 1.0));

  TracedPlot chart = t.plot("loss", {"loss"}, "temperature", "negative log-likelihood");
  const Json& search = input["search"];
  const double temperature = fit_temperature(made, search["low"].as_double(), search["high"].as_double(),
                                             static_cast<int>(search["steps"].as_int()), chart);
  t.set("temperature", temperature);
  t.set("loss after", negative_log_likelihood(made, temperature));
  if (temperature > 0.95 && temperature < 1.05) {
    t.note("The best temperature is almost exactly 1: dividing by it changes almost nothing");
  } else if (temperature > 1.0) {
    t.note("The best temperature is above 1: dividing by it pulls every confidence towards 50%");
  } else {
    t.note("The best temperature is below 1: dividing by it pushes every confidence away from 50%");
  }

  diagram.remove_all(points);
  const Bins after(made, temperature, count);
  show(after, table, diagram, "after", "done");
  const double error_after = after.expected_calibration_error();
  t.set("ECE after", error_after);
  if (error_before < 0.03) {
    t.note("The classifier was already calibrated: every bin was within a few points of the diagonal, and still is");
  } else if (error_after < error_before / 2.0) {
    t.note("One number was enough: the bins now lie along the diagonal, and no prediction changed its answer");
  } else {
    t.note("One temperature cannot fix this: it moves every confidence the same way, and the errors here point both ways");
  }
}

ALGOVIZ_TOPIC("machine-learning/calibration", run)

}  // namespace
