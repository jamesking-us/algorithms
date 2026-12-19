// Kahan summation: carry the low-order part that each floating-point addition rounds away in a second variable,
// the compensation, and feed it back into the next addition. Compared with adding naively, adding the smallest
// first and adding in pairs, against the exact sum.
//
// The terms are whole numbers, so every sum the doubles produce is a whole number too, and the exact sum is
// computed with 64-bit integers. Doubles hold every whole number up to 2^53 exactly; above it they are 2 apart.
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The sum of values[lo:hi], as the sum of its two halves.
double pairwise(const std::vector<double>& values, int lo, int hi) {
  if (hi - lo == 1) return values[lo];
  const int mid = (lo + hi) / 2;
  const double left = pairwise(values, lo, mid);
  const double right = pairwise(values, mid, hi);
  return left + right;
}

// The terms in order of size, smallest first, ties in their original order (insertion sort).
std::vector<std::int64_t> smallest_first(const std::vector<std::int64_t>& terms) {
  std::vector<std::int64_t> order = terms;
  for (std::size_t i = 1; i < order.size(); i++) {
    for (std::size_t k = i; k > 0 && std::llabs(order[k - 1]) > std::llabs(order[k]); k--) {
      std::swap(order[k - 1], order[k]);
    }
  }
  return order;
}

// Add the terms four ways and return the error of each (naive, smallest first, pairwise and Kahan), and last
// the error of the double nearest to the exact sum.
std::vector<std::int64_t> summation(const std::vector<std::int64_t>& terms, Tracer& t) {
  const int n = static_cast<int>(terms.size());
  TracedPlot chart = t.plot("running error", {"naive", "smallest first", "Kahan", "compensation"}, "terms added",
                            "computed - exact", PlotOptions{.steps = {"naive", "smallest first", "Kahan", "compensation"}});
  TracedGrid table = t.table("results", {"naive", "smallest first", "pairwise", "Kahan", "nearest double"}, {"error"});
  const std::vector<std::int64_t> ordered = smallest_first(terms);
  std::int64_t exact = 0;  // the true running sum, in 64-bit integers
  std::int64_t exact_sorted = 0;
  double naive = 0.0;
  double sorted_sum = 0.0;
  double total = 0.0;  // Kahan's running sum
  double c = 0.0;      // Kahan's compensation: minus the part of the sum that has been rounded away
  for (int i = 0; i < n; i++) {
    const double x = static_cast<double>(terms[i]);
    exact += terms[i];
    exact_sorted += ordered[i];
    naive = naive + x;
    sorted_sum = sorted_sum + static_cast<double>(ordered[i]);
    const double y = x - c;      // the term, corrected by what the last addition lost
    const double s = total + y;  // big + small: the low bits of y are lost here
    c = (s - total) - y;         // (what was really added) - (what we meant to add)
    total = s;
    chart.add("naive", i + 1, static_cast<double>(static_cast<std::int64_t>(naive) - exact));
    chart.add("smallest first", i + 1, static_cast<double>(static_cast<std::int64_t>(sorted_sum) - exact_sorted));
    chart.add("Kahan", i + 1, static_cast<double>(static_cast<std::int64_t>(total) - exact));
    chart.add("compensation", i + 1, static_cast<double>(-static_cast<std::int64_t>(c)));
  }
  std::vector<double> values;
  for (std::int64_t v : terms) values.push_back(static_cast<double>(v));
  const double in_pairs = pairwise(values, 0, n);
  const std::int64_t results[4] = {static_cast<std::int64_t>(naive), static_cast<std::int64_t>(sorted_sum),
                                   static_cast<std::int64_t>(in_pairs), static_cast<std::int64_t>(total)};
  std::vector<std::int64_t> errors;
  for (int row = 0; row < 4; row++) {
    const std::int64_t error = results[row] - exact;
    errors.push_back(error);
    table.set(row, 0, static_cast<int>(error));
    table.mark(row, 0, error == 0 ? "done" : "rejected");
  }
  // The exact sum rounded once: the best any sum of doubles can return.
  const std::int64_t nearest = static_cast<std::int64_t>(static_cast<double>(exact));
  table.set(4, 0, static_cast<int>(nearest - exact));
  t.set("exact sum", std::to_string(exact));
  errors.push_back(nearest - exact);
  return errors;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Exact");
  t.legend("rejected", "Off");
  std::vector<std::int64_t> terms;
  for (const Json& v : input["terms"].as_array()) terms.push_back(v.as_int());
  t.note("Add " + std::to_string(terms.size()) +
         " whole numbers in doubles. Up to 2^53 = 9007199254740992 doubles are 1 apart, above it "
         "2 apart, and so on: a sum that falls between two doubles is rounded to the nearer one");
  const std::vector<std::int64_t> errors = summation(terms, t);
  t.set("naive error", static_cast<int>(errors[0]));
  t.set("Kahan error", static_cast<int>(errors[3]));
  t.note("Off by: naive " + std::to_string(errors[0]) + ", smallest first " + std::to_string(errors[1]) + ", pairwise " +
         std::to_string(errors[2]) + ", Kahan " + std::to_string(errors[3]));
  if (errors[4] == 0) {
    t.note("The exact sum is itself a double, so a perfect method would be off by 0");
  } else {
    t.note("The exact sum falls between two doubles: the nearer is off by " + std::to_string(errors[4]) +
           ", and no method can do better");
  }
  if (errors[3] != errors[4]) {
    std::int64_t size = 0;
    for (std::int64_t v : terms) size += std::llabs(v);
    t.note("Kahan's promise is an error of about two roundings of the sum of the sizes of the terms, " +
           std::to_string(size) + " here, not of the sum itself: when terms cancel, the compensation is rounded away too");
  }
}

ALGOVIZ_TOPIC("mathematics/kahan-summation", run)

}  // namespace
