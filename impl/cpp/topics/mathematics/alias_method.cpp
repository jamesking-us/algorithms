// The alias method (Vose's version): rearrange n probabilities into n columns of equal height, each holding
// at most two outcomes, so that a sample takes one uniform column and one biased coin, whatever n is.
//
// Shares are kept exactly as integers: a weight w out of a total W becomes w * n, and a full column is W.
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

using Box = std::vector<std::pair<double, double>>;

// The number to two decimal places without trailing zeros, written the same way in every language.
std::string decimal(double value) {
  const long long hundredths = static_cast<long long>(std::floor(std::fabs(value) * 100.0 + 0.5));
  std::string text = std::to_string(hundredths / 100);
  if (hundredths % 100 != 0) {
    text += "." + std::to_string(hundredths % 100 / 10);
    if (hundredths % 10 != 0) text += std::to_string(hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? "-" + text : text;
}

// The rectangle of column i from height lo to height hi.
Box bar(int i, double lo, double hi) { return {{i + 0.1, lo}, {i + 0.9, lo}, {i + 0.9, hi}, {i + 0.1, hi}}; }

int index_of(const std::vector<std::string>& labels, const std::string& label) {
  return static_cast<int>(std::find(labels.begin(), labels.end(), label) - labels.begin());
}

struct Table {
  std::vector<int> own;          // each column's own share, out of the total weight
  std::vector<int> alias;        // the outcome that fills the rest of the column, or -1
  std::vector<int> own_point;    // the plane point for the column's own part
  std::vector<int> alias_point;  // the plane point for its alias part, or -1
};

// Vose's construction.
Table build(TracedPlane& plane, const std::vector<std::string>& labels, const std::vector<int>& weights, Tracer& t) {
  const int n = static_cast<int>(weights.size());
  int total = 0;
  for (int w : weights) total += w;
  std::vector<int> scaled;  // the share of each outcome, times n: a full column is `total`
  for (int w : weights) scaled.push_back(w * n);
  Table table{std::vector<int>(n, 0), std::vector<int>(n, -1), std::vector<int>(n, -1), std::vector<int>(n, -1)};
  TracedSymbolStack small = t.symbol_stack("small");
  TracedSymbolStack large = t.symbol_stack("large");
  for (int i = 0; i < n; i++) {
    plane.path(labels[i], bar(i, 0.0, static_cast<double>(scaled[i]) / total), true,
               scaled[i] < total ? "frontier" : "visited", true);
  }
  for (int i = 0; i < n; i++) {
    if (scaled[i] < total) {
      small.push(labels[i]);
    } else {
      large.push(labels[i]);
    }
  }
  t.note("Each outcome's probability times n is drawn as a bar: a full column is 1. Bars below 1 go on the small "
         "list, the rest on the large list");
  while (!small.empty() && !large.empty()) {
    const int lo = index_of(labels, small.pop());
    const int hi = index_of(labels, large.pop());
    table.own[lo] = scaled[lo];
    table.alias[lo] = hi;
    const double top = static_cast<double>(scaled[lo]) / total;
    plane.path(labels[lo], bar(lo, 0.0, top), true, "done", true);
    plane.path(labels[hi] + " in column " + labels[lo], bar(lo, top, 1.0), true, "path", true);
    table.own_point[lo] = plane.add(lo + 0.5, top / 2, labels[lo]);
    table.alias_point[lo] = plane.add(lo + 0.5, (top + 1.0) / 2, labels[hi], "diamond");
    scaled[hi] = scaled[hi] + scaled[lo] - total;  // what the large one gave away to fill the column
    plane.path(labels[hi], bar(hi, 0.0, static_cast<double>(scaled[hi]) / total), true,
               scaled[hi] < total ? "frontier" : "visited", true);
    if (scaled[hi] < total) {
      small.push(labels[hi]);
    } else {
      large.push(labels[hi]);
    }
  }
  // Whatever is left is exactly full: the shares always add up to n columns.
  for (TracedSymbolStack* stack : {&large, &small}) {
    while (!stack->empty()) {
      const int i = index_of(labels, stack->pop());
      table.own[i] = total;
      plane.path(labels[i], bar(i, 0.0, 1.0), true, "done", true);
      table.own_point[i] = plane.add(i + 0.5, 0.5, labels[i]);
    }
  }
  return table;
}

// One draw: a column uniformly at random, then a coin that keeps the column's own outcome with probability
// own / total. Returns the outcome and the column.
std::pair<int, int> sample(const Table& table, int total, Prng& prng) {
  const int column = prng.next_int(static_cast<int>(table.own.size()));
  const int coin = prng.next_int(total);
  return {coin < table.own[column] ? column : table.alias[column], column};
}

// The plain way to draw: a point along the weights laid end to end, found by walking the running sum.
// Returns the number of comparisons.
int linear_search(const std::vector<int>& weights, Prng& prng) {
  int total = 0;
  for (int w : weights) total += w;
  const int point = prng.next_int(total);
  int running = 0;
  for (int i = 0; i < static_cast<int>(weights.size()); i++) {
    running += weights[i];
    if (point < running) return i + 1;
  }
  return static_cast<int>(weights.size());
}

// Build the table, draw `samples` outcomes from it and return how often each came up.
std::vector<int> alias_method(const std::vector<std::string>& labels, const std::vector<int>& weights, int samples,
                              int shown, Prng& prng, Tracer& t) {
  const int n = static_cast<int>(weights.size());
  int total = 0;
  for (int w : weights) total += w;
  const double tallest = static_cast<double>(*std::max_element(weights.begin(), weights.end()) * n) / total;
  TracedPlane plane = t.plane("columns", Json(Json::Object{{"x_min", 0},
                                                           {"x_max", n},
                                                           {"y_min", 0},
                                                           {"y_max", 1.15 * std::max(1.0, tallest)},
                                                           {"x_label", "column"},
                                                           {"y_label", "probability times n"}}));
  plane.path("full", {{0.0, 1.0}, {static_cast<double>(n), 1.0}});
  const Table table = build(plane, labels, weights, t);
  t.note("Every column is full and holds at most two outcomes. To sample: pick a column (1 in " + std::to_string(n) +
         "), then keep its own outcome with probability equal to its own height, else take its alias");
  std::vector<int> counts(n, 0);
  TracedArray histogram = t.labelled_array("samples", counts, labels);
  for (int k = 0; k < samples; k++) {
    if (k == shown) {
      t.note("Skipping ahead: " + std::to_string(samples - shown) + " more samples, each one column and one coin");
      t.pause();
    }
    const auto [outcome, column] = sample(table, total, prng);
    counts[outcome]++;
    if (k < shown) {
      plane.probe(outcome == column ? table.own_point[column] : table.alias_point[column]);
      histogram.set(outcome, counts[outcome]);
    }
  }
  t.resume();
  for (int i = 0; i < n; i++) histogram.set(i, counts[i]);
  TracedGrid check = t.table("check", {"target", "drawn"}, labels);
  for (int i = 0; i < n; i++) {
    check.set(0, i, samples * weights[i] / total);
    check.set(1, i, counts[i]);
  }
  int comparisons = 0;
  for (int k = 0; k < samples; k++) comparisons += linear_search(weights, prng);
  t.set("linear search comparisons", comparisons);
  t.note("The target row is samples x probability, rounded down. Drawing the same number by walking the running sum took " +
         decimal(static_cast<double>(comparisons) / samples) +
         " comparisons per sample on average; the alias table takes one column and one coin, however many outcomes "
         "there are");
  return counts;
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "Below 1: small");
  t.legend("visited", "1 or more: large");
  t.legend("done", "Own share");
  t.legend("path", "Alias share");
  std::vector<std::string> labels;
  for (const Json& label : input["labels"].as_array()) labels.push_back(label.as_string());
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  alias_method(labels, input["weights"].as_int_vector(), static_cast<int>(input["samples"].as_int()),
               static_cast<int>(input["shown"].as_int()), prng, t);
}

ALGOVIZ_TOPIC("mathematics/alias-method", run)

}  // namespace
