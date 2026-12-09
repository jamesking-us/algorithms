// A sparse table: the minimum of every block whose length is a power of two, so that the minimum of any range is one comparison of two overlapping blocks.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::vector<std::string> row_labels(int levels) {
  std::vector<std::string> rows;
  for (int k = 0; k < levels; ++k) {
    rows.push_back("len " + std::to_string(1 << k));
  }
  return rows;
}

std::vector<std::string> column_labels(int n) {
  std::vector<std::string> cols;
  for (int i = 0; i < n; ++i) {
    cols.push_back(std::to_string(i));
  }
  return cols;
}

// Range-minimum queries over a fixed array of integers, each answered in O(1).
//
// sparse[k][i] is the minimum of the 2^k values that start at i: values[i .. i + 2^k - 1].
// log[m] is the largest k with 2^k <= m. A range of length m is covered exactly by two
// blocks of length 2^log[m]: one that starts at its left end and one that ends at its
// right end. They may overlap, which does not matter for a minimum.
class SparseTable {
 public:
  SparseTable(Tracer& t, const std::vector<int>& values)
      : t_(t),
        n_(static_cast<int>(values.size())),
        values_(t.array("values", values)),
        log_(t.array("log", std::vector<int>(static_cast<std::size_t>(n_ + 1), 0))),
        levels_(build_log()),
        sparse_(t.table("sparse", row_labels(levels_), column_labels(n_))) {
    t.legend("path", "Block used");
    build_table();
  }

  // The minimum of values[lo..hi], both ends included: two table reads, whatever the length.
  int range_min(int lo, int hi) {
    clear_marks();
    int length = hi - lo + 1;
    values_.range("query", lo, hi);
    int k = log_.get(length);
    int width = 1 << k;
    t_.note("Length " + std::to_string(length) + ": log[" + std::to_string(length) + "] = " + std::to_string(k) +
            ", so two blocks of length " + std::to_string(width) + ", one from " + std::to_string(lo) +
            " and one ending at " + std::to_string(hi));
    values_.range("left", lo, lo + width - 1);
    values_.range("right", hi - width + 1, hi);
    int left = sparse_.get(k, lo);
    mark(k, lo);
    int right = sparse_.get(k, hi - width + 1);
    mark(k, hi - width + 1);
    int smallest = std::min(left, right);
    t_.set("min", smallest);
    return smallest;
  }

 private:
  // log[1] = 0, and halving a length takes one off its logarithm: log[m] = log[m / 2] + 1.
  // Returns the number of rows the table needs: one for each block length 1, 2, 4, ... up to n.
  int build_log() {
    log_.mark(0, "rejected");  // no range has length 0
    t_.note("The log table: log[m] is the largest k with 2^k <= m");
    for (int m = 2; m <= n_; ++m) {
      int half = log_.get(m / 2);
      log_.set(m, half + 1);
    }
    return log_.peek(n_) + 1;
  }

  // Row 0 is the values. Each block of row k is two neighbouring blocks of row k - 1.
  void build_table() {
    t_.note("Row len 1: a block of one value is its own minimum");
    for (int i = 0; i < n_; ++i) {
      int value = values_.get(i);
      sparse_.set(0, i, value);
    }
    for (int k = 1; k < levels_; ++k) {
      int width = 1 << k;
      int half = width / 2;
      t_.note("Row len " + std::to_string(width) + ": the smaller of two blocks of length " + std::to_string(half) +
              " from the row above");
      for (int i = 0; i + width <= n_; ++i) {
        values_.range("block", i, i + width - 1);
        int left = sparse_.get(k - 1, i);
        int right = sparse_.get(k - 1, i + half);
        sparse_.set(k, i, std::min(left, right));
      }
    }
    values_.range("block", 0, -1);
  }

  void mark(int k, int i) {
    sparse_.mark(k, i, "path");
    marked_.emplace_back(k, i);
  }

  // Remove the marks the previous query left on the table.
  void clear_marks() {
    for (const auto& [k, i] : marked_) {
      sparse_.mark(k, i, "idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  int n_;
  TracedArray values_;
  TracedArray log_;
  int levels_;
  TracedGrid sparse_;
  std::vector<std::pair<int, int>> marked_;  // cells the last query marked
};

void run(const Json& input, Tracer& t) {
  SparseTable table(t, input["values"].as_int_vector());
  for (const Json& query : input["queries"].as_array()) {
    table.range_min(static_cast<int>(query[0].as_int()), static_cast<int>(query[1].as_int()));
  }
}

ALGOVIZ_TOPIC("trees/sparse-table", run)

}  // namespace
