// Split conformal prediction: turning a classifier's scores into sets of classes with a coverage promise.
//
// A calibration set the classifier has not seen gives one number per example: how far the classifier was from
// being sure of the true class. A high quantile of those numbers becomes a threshold, and for a new example
// every class that is not further off than the threshold goes into the prediction set. If the new examples
// are like the calibration ones, the true class is in the set at least as often as was asked for.
//
// The classifier itself is a stand-in: its scores are generated, stronger for the true class, plus noise.
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Vector = std::vector<double>;

const double EVERYTHING = 2.0;  // a threshold no score can exceed: every class is included

Vector softmax(const Vector& logits) {
  Vector exps;
  for (double v : logits) exps.push_back(fmath::exp(v));
  double total = 0.0;
  for (double e : exps) total += e;
  for (double& e : exps) e /= total;
  return exps;
}

// One example: its true class, and the probabilities the stand-in classifier gives to each class.
struct Example {
  int label;
  Vector probabilities;

  Example(Prng& prng, int classes, double strength) : label(prng.next_int(classes)) {
    Vector logits;
    for (int k = 0; k < classes; k++) {
      const double noise = prng.next_gaussian();
      logits.push_back((k == label ? strength : 0.0) + noise);
    }
    probabilities = softmax(logits);
  }

  // The non-conformity score of class k: 1 minus its probability. Small means "fits well".
  double score(int k) const { return 1.0 - probabilities[static_cast<std::size_t>(k)]; }
};

// A sorted copy, smallest first, by insertion sort.
Vector in_order(const Vector& scores) {
  Vector ordered = scores;
  for (std::size_t a = 1; a < ordered.size(); a++) {
    std::size_t b = a;
    while (b > 0 && ordered[b] < ordered[b - 1]) {
      std::swap(ordered[b], ordered[b - 1]);
      b--;
    }
  }
  return ordered;
}

// Which of the sorted calibration scores to use: the ⌈(count + 1)·target/100⌉-th smallest.
//
// The "+ 1" stands for the new example itself; without it the sets come out slightly too small.
int rank_needed(int count, int target) { return ((count + 1) * target + 99) / 100; }

double threshold_from(const Vector& ordered, int rank) {
  return rank <= static_cast<int>(ordered.size()) ? ordered[static_cast<std::size_t>(rank) - 1] : EVERYTHING;
}

int hundredths(double x) { return static_cast<int>(x * 100.0 + 0.5); }

void run(const Json& input, Tracer& t) {
  std::vector<std::string> names;
  for (const Json& name : input["classes"].as_array()) names.push_back(name.as_string());
  const int classes = static_cast<int>(names.size());
  const int target = static_cast<int>(input["target"].as_int());
  const int count = static_cast<int>(input["calibration"].as_int());
  const int tests = static_cast<int>(input["test"].as_int());
  const int runs = static_cast<int>(input["runs"].as_int());
  const int shown = static_cast<int>(input["shown"].as_int());
  const int every = static_cast<int>(input["every"].as_int());
  const double strength = input["strength"].as_double();
  const double test_strength = input["test_strength"].as_double();
  const bool shifted = test_strength != strength;
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  t.legend("active", "In the prediction set");
  t.legend("target", "True class left out");
  t.set("coverage asked for %", target);
  t.set("calibration points", count);

  std::optional<TracedGrid> table;
  std::optional<TracedPlot> coverage;
  std::optional<TracedPlot> sizes;
  std::optional<TracedGrid> summary;
  int lowest = tests;  // the fewest and the most test sets that any one run covered
  int highest = 0;
  int covered_overall = 0;
  for (int attempt = 0; attempt < runs; attempt++) {
    // Calibrate: score every calibration example by its true class, and read off the threshold.
    Vector scores;
    for (int n = 0; n < count; n++) {
      const Example example(prng, classes, strength);
      scores.push_back(example.score(example.label));
    }
    const Vector ordered = in_order(scores);
    const int rank = rank_needed(count, target);
    const double threshold = threshold_from(ordered, rank);
    if (attempt == 0) {
      TracedPlot ranks = t.plot("calibration scores", {"sorted scores", "threshold"}, "rank", "calibration score");
      for (int k = 0; k < count; k++) ranks.add("sorted scores", k + 1, ordered[static_cast<std::size_t>(k)]);
      t.set("rank needed", rank);
      if (rank <= count) {
        ranks.add("threshold", 1, threshold);
        ranks.add("threshold", count, threshold);
        t.set("threshold", threshold);
        t.note("The calibration scores in order: the threshold is score number " + std::to_string(rank) + " of " +
               std::to_string(count) + ", so " + std::to_string(rank) + " of the " + std::to_string(count) +
               " fall at or below it");
      } else {
        t.note(std::to_string(count) + " calibration points are too few for " + std::to_string(target) +
               "%: the rank needed, " + std::to_string(rank) +
               ", is past the end, so every class has to go into every set");
      }
      std::vector<std::string> columns = names;
      columns.push_back("set size");
      table.emplace(t.table("test points", {}, columns));
      coverage.emplace(
          t.plot("coverage", {"covered so far", "asked for"}, "test points", "coverage %"));
      sizes.emplace(t.plot("set size", {"average set size"}, "test points", "classes per set"));
      coverage->add("asked for", 0, target);
      coverage->add("asked for", tests, target);
    }

    // Predict: a class goes into the set when its score is within the threshold.
    int covered = 0;
    int size_total = 0;
    for (int j = 0; j < tests; j++) {
      const Example example(prng, classes, test_strength);
      int size = 0;
      bool holds_truth = false;
      int row = -1;
      if (attempt == 0 && j < shown) {
        row = table->add_row(std::to_string(j + 1) + " " + names[static_cast<std::size_t>(example.label)]);
      }
      for (int k = 0; k < classes; k++) {
        const bool inside = example.score(k) <= threshold;
        if (inside) {
          size++;
          if (k == example.label) holds_truth = true;
        }
        if (row >= 0) {
          table->set(row, k, hundredths(example.probabilities[static_cast<std::size_t>(k)]));
          if (inside) {
            table->mark(row, k, "active");
          } else if (k == example.label) {
            table->mark(row, k, "target");
          }
        }
      }
      if (row >= 0) table->set(row, classes, size);
      if (holds_truth) covered++;
      size_total += size;
      if (attempt == 0 && ((j + 1) % every == 0 || j + 1 == tests)) {
        coverage->add("covered so far", j + 1, covered * 100.0 / (j + 1));
        sizes->add("average set size", j + 1, static_cast<double>(size_total) / (j + 1));
      }
    }

    if (covered < lowest) lowest = covered;
    if (covered > highest) highest = covered;
    covered_overall += covered;
    if (attempt == 0) {
      t.set("coverage %", covered * 100.0 / tests);
      t.set("average set size", static_cast<double>(size_total) / tests);
    }
    if (runs > 1) {
      if (attempt == 0) {
        summary.emplace(t.table("runs", {}, {"threshold", "coverage %", "average set size"}));
        t.note("That was one calibration set. " + std::to_string(runs - 1) +
               " more runs follow, each with fresh calibration and test points");
      }
      const int line = summary->add_row("run " + std::to_string(attempt + 1));
      if (rank <= count) {
        summary->set_real(line, 0, threshold);
      } else {
        summary->set_text(line, 0, "none");
      }
      summary->set_real(line, 1, covered * 100.0 / tests);
      summary->set_real(line, 2, static_cast<double>(size_total) / tests);
      if (covered * 100 < target * tests) summary->mark(line, 1, "target");
    }
  }

  const int total = tests * runs;
  const bool met = covered_overall * 100 >= target * total;
  const std::string held =
      std::to_string(covered_overall) + " of the " + std::to_string(total) + " test sets hold the true class";
  if (runs > 1) {
    t.set("coverage over all runs %", covered_overall * 100.0 / total);
    t.note("Between " + std::to_string(lowest) + " and " + std::to_string(highest) + " of each run's " +
           std::to_string(tests) + " test sets hold the true class: with " + std::to_string(count) +
           " calibration points the threshold is partly luck");
  }
  if (met && runs > 1) {
    t.note("Over all the runs " + held + "; " + std::to_string(target) +
           "% was asked for. The promise is about this average, not about any one run");
  } else if (met) {
    t.note(held + "; " + std::to_string(target) + "% was asked for");
  } else if (shifted) {
    t.note("The test points are not like the calibration points, so the promise no longer applies: only " + held +
           ", short of " + std::to_string(target) + "%");
  } else {
    t.note(held + ", below " + std::to_string(target) +
           "%: the promise is an average over calibration sets, and a single test set can fall either side");
  }
}

ALGOVIZ_TOPIC("machine-learning/conformal-prediction", run)

}  // namespace
