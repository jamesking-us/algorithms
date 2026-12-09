// Pascal's triangle: each row of binomial coefficients is built from the row above, every entry the sum of the two above it.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Fill a table with rows 0 to rows - 1 of the triangle: row n, column k holds C(n, k), the ways to choose k of n.
// rows must be at most 32, so that every entry is below 2^31.
TracedGrid build(int rows, Tracer& t) {
  std::vector<std::string> labels;
  for (int k = 0; k < rows; k++) {
    labels.push_back(std::to_string(k));
  }
  TracedGrid triangle = t.table("triangle", labels, labels);
  for (int n = 0; n < rows; n++) {
    triangle.set(n, 0, 1);  // one way to choose nothing
    for (int k = 1; k < n; k++) {
      // Choose k of n: either the last item is left out (k of the n - 1 others) or it is taken (k - 1 of them).
      const int left = triangle.get(n - 1, k - 1);
      const int right = triangle.get(n - 1, k);
      triangle.set(n, k, left + right);
    }
    if (n > 0) {
      triangle.set(n, n, 1);  // one way to choose everything
    }
  }
  return triangle;
}

// Add up each row into a table beside the triangle: row n sums to 2^n.
std::vector<int> row_sums(TracedGrid& triangle, Tracer& t) {
  const int rows = triangle.rows();
  std::vector<std::string> labels;
  for (int n = 0; n < rows; n++) {
    labels.push_back(std::to_string(n));
  }
  TracedGrid sums = t.table("row sums", labels, {"sum"});
  std::vector<int> totals;
  for (int n = 0; n < rows; n++) {
    int total = 0;
    for (int k = 0; k <= n; k++) {
      total += triangle.get(n, k);
    }
    sums.set(n, 0, total);
    totals.push_back(total);
  }
  t.note("Every row sums to a power of two: row " + std::to_string(rows - 1) + " gives " +
         std::to_string(totals.back()) + ", the number of subsets of " + std::to_string(rows - 1) + " things");
  return totals;
}

// Add column `column` from its first entry down to row `last`; the total is the entry below and to the right.
int hockey_stick(TracedGrid& triangle, int column, int last, Tracer& t) {
  int total = 0;
  for (int n = column; n <= last; n++) {
    triangle.mark(n, column, "path");
    total += triangle.get(n, column);
    t.set("total", total);
  }
  triangle.mark(last + 1, column + 1, "target");
  const int below = triangle.get(last + 1, column + 1);
  t.note("C(" + std::to_string(column) + ", " + std::to_string(column) + ") + … + C(" + std::to_string(last) + ", " +
         std::to_string(column) + ") = " + std::to_string(total) + " = C(" + std::to_string(last + 1) + ", " +
         std::to_string(column + 1) + "): the hockey stick");
  return below;
}

// Add the entries on each shallow diagonal, n + k = d, going up and to the right: the totals are Fibonacci numbers.
std::vector<int> shallow_diagonals(TracedGrid& triangle, Tracer& t) {
  const int rows = triangle.rows();
  std::vector<std::string> labels;
  for (int d = 0; d < rows; d++) {
    labels.push_back(std::to_string(d));
  }
  TracedGrid sums = t.table("diagonal sums", labels, {"sum"});
  std::vector<int> totals;
  for (int d = 0; d < rows; d++) {
    int total = 0;
    for (int k = 0; k <= d / 2; k++) {  // row d - k, column k: below the end of the row while k <= d - k
      triangle.mark(d - k, k, "active");
      total += triangle.get(d - k, k);
    }
    sums.set(d, 0, total);
    totals.push_back(total);
    for (int k = 0; k <= d / 2; k++) {
      triangle.mark(d - k, k, "idle");
    }
  }
  std::string listed;
  for (std::size_t i = 0; i < totals.size(); i++) {
    listed += (i > 0 ? ", " : "") + std::to_string(totals[i]);
  }
  t.note("Each diagonal sum is the sum of the two before it: " + listed);
  return totals;
}

// Mark the odd entries. Taken modulo 2, the triangle draws Sierpiński's triangle.
int odd_entries(TracedGrid& triangle, Tracer& t) {
  int count = 0;
  for (int n = 0; n < triangle.rows(); n++) {
    for (int k = 0; k <= n; k++) {
      if (triangle.value(n, k) % 2 == 1) {  // every entry was just written: look without reading it again
        triangle.mark(n, k, "done");
        count++;
      }
    }
  }
  t.note(std::to_string(count) +
         " of the entries are odd: modulo 2, each row is the one above added to itself shifted by one");
  return count;
}

void run(const Json& input, Tracer& t) {
  TracedGrid triangle = build(static_cast<int>(input["rows"].as_int()), t);
  const std::string& show = input["show"].as_string();
  if (show == "row-sums") {
    row_sums(triangle, t);
  } else if (show == "hockey-stick") {
    hockey_stick(triangle, static_cast<int>(input["column"].as_int()), static_cast<int>(input["last"].as_int()), t);
  } else if (show == "diagonals") {
    shallow_diagonals(triangle, t);
  } else {
    odd_entries(triangle, t);
  }
}

ALGOVIZ_TOPIC("mathematics/pascals-triangle", run)

}  // namespace
