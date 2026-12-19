// ROC curves, AUC and precision-recall: how good is a classifier's score at putting positives above negatives?
//
// Every example has a score and a true class. A threshold turns scores into answers: at or above it, "positive".
// Lowering the threshold from the top score to the bottom one lets the examples in one at a time, and each step
// moves the true positive rate (the share of positives let in) or the false positive rate (the share of negatives
// let in). The ROC curve plots one against the other; the area under it (AUC) is computed by the trapezoid rule and
// checked against its other meaning: the share of positive-negative pairs that the scores put in the right order.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Scores from 0 to 100, scattered around a mean, rounded to a multiple of `step`. A stand-in classifier.
std::vector<int> make_scores(Prng& prng, int count, double mean, double spread, int step) {
  std::vector<int> scores;
  for (int n = 0; n < count; n++) {
    double value = mean + spread * prng.next_gaussian();
    value = value < 0.0 ? 0.0 : (value > 100.0 ? 100.0 : value);
    const int whole = static_cast<int>(value + 0.5);
    scores.push_back((whole + step / 2) / step * step);
  }
  return scores;
}

// The examples from the highest score to the lowest; on a tie positives first, then by number.
std::vector<int> ranked(const std::vector<int>& scores, const std::vector<bool>& positive) {
  std::vector<int> order;
  for (int k = 0; k < static_cast<int>(scores.size()); k++) order.push_back(k);
  std::sort(order.begin(), order.end(), [&](int a, int b) {
    const auto i = static_cast<std::size_t>(a);
    const auto j = static_cast<std::size_t>(b);
    if (scores[i] != scores[j]) return scores[i] > scores[j];
    if (positive[i] != positive[j]) return static_cast<bool>(positive[i]);
    return a < b;
  });
  return order;
}

// The other meaning of AUC: the share of (positive, negative) pairs where the positive scores higher, a tie
// counting one half. Every pair is compared.
double pair_auc(const std::vector<int>& scores, const std::vector<bool>& positive) {
  long halves = 0;
  long pairs = 0;
  for (std::size_t p = 0; p < scores.size(); p++) {
    if (!positive[p]) continue;
    for (std::size_t n = 0; n < scores.size(); n++) {
      if (positive[n]) continue;
      pairs++;
      if (scores[p] > scores[n]) {
        halves += 2;
      } else if (scores[p] == scores[n]) {
        halves += 1;
      }
    }
  }
  return static_cast<double>(halves) / (2.0 * static_cast<double>(pairs));
}

void run(const Json& input, Tracer& t) {
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const int step = static_cast<int>(input["step"].as_int());
  const int total_positive = static_cast<int>(input["positives"].as_int());
  const int total_negative = static_cast<int>(input["negatives"].as_int());
  std::vector<int> scores =
      make_scores(prng, total_positive, input["positive_mean"].as_double(), input["spread"].as_double(), step);
  const std::vector<int> negatives =
      make_scores(prng, total_negative, input["negative_mean"].as_double(), input["spread"].as_double(), step);
  scores.insert(scores.end(), negatives.begin(), negatives.end());
  std::vector<bool> positive;
  for (int k = 0; k < static_cast<int>(scores.size()); k++) positive.push_back(k < total_positive);
  t.legend("done", "True positive (let in)");
  t.legend("rejected", "False positive (let in)");

  const std::vector<int> order = ranked(scores, positive);
  std::vector<int> values;
  std::vector<std::string> labels;
  for (int k : order) {
    values.push_back(scores[static_cast<std::size_t>(k)]);
    labels.push_back(positive[static_cast<std::size_t>(k)] ? "+" : "-");
  }
  TracedArray bars = t.labelled_array("scores", values, labels);
  TracedPlane roc = t.plane("ROC curve", input["plane"]);
  roc.path("chance", {{0.0, 0.0}, {1.0, 1.0}}, false, "visited");
  roc.path("ROC", {{0.0, 0.0}}, false, "path");
  std::vector<std::pair<double, double>> curve = {{0.0, 0.0}};
  TracedPlot chart = t.plot("precision-recall", {"precision"}, "recall", "precision", {.y_min = 0, .y_max = 1});
  chart.reference("share of positives",
                  static_cast<double>(total_positive) / static_cast<double>(total_positive + total_negative));

  int true_positives = 0;
  int false_positives = 0;
  double area = 0.0;
  std::size_t i = 0;
  while (i < order.size()) {
    const int threshold = scores[static_cast<std::size_t>(order[i])];
    t.set("threshold", threshold);
    // Everything scoring at least the threshold is let in together: tied examples move as one.
    while (i < order.size() && scores[static_cast<std::size_t>(order[i])] == threshold) {
      if (positive[static_cast<std::size_t>(order[i])]) {
        true_positives++;
        bars.mark(static_cast<int>(i), "done");
      } else {
        false_positives++;
        bars.mark(static_cast<int>(i), "rejected");
      }
      i++;
    }
    bars.pointer("threshold", static_cast<int>(i) - 1);
    t.set("true positives", true_positives);
    t.set("false positives", false_positives);
    const double x = static_cast<double>(false_positives) / total_negative;
    const double y = static_cast<double>(true_positives) / total_positive;
    area += (x - curve.back().first) * (y + curve.back().second) / 2.0;
    curve.emplace_back(x, y);
    roc.extend("ROC", x, y);
    chart.add("precision", static_cast<double>(true_positives) / total_positive,
              static_cast<double>(true_positives) / (true_positives + false_positives));
  }

  std::vector<std::pair<double, double>> region = curve;
  region.emplace_back(1.0, 0.0);
  roc.path("area", region, true, "path", true);
  t.set("AUC by trapezoids", area);
  t.set("AUC by pairs", pair_auc(scores, positive));
  t.note("The area under the curve is the share of positive-negative pairs the scores put in order, a tie counting "
         "half: " +
         std::to_string(total_positive * total_negative) + " pairs, the same number both ways");
  if (total_negative >= 4 * total_positive) {
    t.note("With " + std::to_string(total_negative) + " negatives to " + std::to_string(total_positive) +
           " positives a small false positive rate is still many false positives: the ROC curve looks good while "
           "precision falls towards the share of positives");
  } else if (area < 0.6) {
    t.note("The curve hugs the diagonal: the scores barely separate the classes, and the area is near one half");
  }
}

ALGOVIZ_TOPIC("machine-learning/roc-curves", run)

}  // namespace
