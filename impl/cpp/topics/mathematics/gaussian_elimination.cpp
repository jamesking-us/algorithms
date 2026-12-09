// Gaussian elimination: solve a system of linear equations by clearing one column at a time, in whole numbers.
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Exchange two equations. The system keeps the same solutions.
void swap_rows(TracedGrid& m, int a, int b) {
  for (int j = 0; j < m.cols(); j++) {
    const int upper = m.value(a, j);
    const int lower = m.value(b, j);
    m.set(a, j, lower);
    m.set(b, j, upper);
  }
}

// The fraction in lowest terms, such as -3/2, or as a whole number when the denominator is 1.
std::string fraction_text(std::int64_t numerator, std::int64_t denominator) {
  std::int64_t a = std::abs(numerator), b = std::abs(denominator);
  while (b != 0) {
    const std::int64_t rest = a % b;
    a = b;
    b = rest;
  }
  const std::int64_t sign = (numerator < 0) != (denominator < 0) ? -1 : 1;
  const std::int64_t top = sign * (std::abs(numerator) / a), bottom = std::abs(denominator) / a;
  return bottom == 1 ? std::to_string(top) : std::to_string(top) + "/" + std::to_string(bottom);
}

// Solve n equations in n unknowns. Row i of m holds the coefficients of equation i, then its right-hand side.
//
// Return the unknowns as fractions in lowest terms, or nothing if the equations do not have exactly one
// solution. Every step stays in whole numbers (Bareiss's form of elimination), so nothing is rounded.
std::optional<std::vector<std::string>> solve(TracedGrid& m, const std::vector<std::string>& names, Tracer& t) {
  const int n = m.rows();
  std::int64_t previous = 1;  // the pivot of the step before; every entry a step computes is divisible by it
  for (int k = 0; k < n; k++) {
    // Partial pivoting: of the entries in column k on or below the diagonal, take the largest in size.
    int pivot_row = k;
    int largest = std::abs(m.get(k, k));
    for (int i = k + 1; i < n; i++) {
      const int size = std::abs(m.get(i, k));
      if (size > largest) {
        pivot_row = i;
        largest = size;
      }
    }
    if (largest == 0) {
      for (int i = k; i < n; i++) {
        m.mark(i, k, "rejected");
      }
      t.note("No equation is left to fix " + names[k] + ": the system does not have exactly one solution");
      return std::nullopt;
    }
    if (pivot_row != k) {
      t.note("Swap rows " + std::to_string(k + 1) + " and " + std::to_string(pivot_row + 1) + " to bring " +
             std::to_string(m.value(pivot_row, k)) + " onto the diagonal");
      swap_rows(m, k, pivot_row);
    }
    m.mark(k, k, "pivot");
    const std::int64_t pivot = m.value(k, k);

    // Clear column k below the pivot: pivot times the row, minus the row's own entry times the pivot row.
    for (int i = k + 1; i < n; i++) {
      const std::int64_t factor = m.get(i, k);
      for (int j = k + 1; j <= n; j++) {
        const std::int64_t above = m.get(k, j);
        const std::int64_t here = m.get(i, j);
        m.set(i, j, static_cast<int>((pivot * here - factor * above) / previous));  // the division leaves no remainder
      }
      m.set(i, k, 0);
    }
    previous = pivot;
  }

  // Back-substitution, last equation first. The last pivot is a common denominator for every unknown.
  const std::int64_t common = m.value(n - 1, n - 1);
  std::vector<std::int64_t> numerators(n, 0);  // unknown i is numerators[i] / common
  std::vector<std::string> solution(n);
  for (int i = n - 1; i >= 0; i--) {
    std::int64_t total = common * m.get(i, n);
    for (int j = i + 1; j < n; j++) {
      total -= m.get(i, j) * numerators[j];  // move the unknowns already found to the right-hand side
    }
    numerators[i] = total / m.get(i, i);  // again without remainder
    m.mark(i, i, "done");
    solution[i] = fraction_text(numerators[i], common);
    t.set(names[i], solution[i]);
  }
  return solution;
}

void run(const Json& input, Tracer& t) {
  TracedGrid m = t.grid("matrix", input["system"]);
  std::vector<std::string> names;
  for (const Json& name : input["system"]["col_labels"].as_array()) names.push_back(name.as_string());
  solve(m, names, t);
}

ALGOVIZ_TOPIC("mathematics/gaussian-elimination", run)

}  // namespace
