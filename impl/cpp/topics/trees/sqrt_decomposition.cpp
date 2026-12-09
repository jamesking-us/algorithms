// Square-root decomposition: cut an array into blocks of about sqrt(n) values and keep each block's sum, so that a range sum reads O(sqrt n) numbers.
#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Range sums with point updates over blocks of `size` values.
//
// Block k covers values[k * size .. (k + 1) * size - 1] (the last block may be shorter) and
// blocks[k] is their sum. `size` is the smallest number whose square is at least n.
class SqrtDecomposition {
 public:
  SqrtDecomposition(Tracer& t, const std::vector<int>& values)
      : t_(t),
        n_(static_cast<int>(values.size())),
        size_(block_size(n_)),
        count_((n_ + size_ - 1) / size_),
        values_(t.array("values", values)),
        blocks_(t.array("blocks", std::vector<int>(static_cast<std::size_t>(count_), 0))) {
    t_.set("block size", size_);
    build();
  }

  // The sum of values[lo..hi], both ends included.
  int range_sum(int lo, int hi) {
    clear_marks();
    values_.range("query", lo, hi);
    int first = lo / size_;
    int last = hi / size_;
    int total = 0;
    if (first == last) {
      t_.note("Both ends are in one block: add up the values one by one");
      total += add_values(first, lo, hi);
    } else {
      total += add_values(first, lo, block(first).second);
      for (int k = first + 1; k < last; ++k) {
        mark(k, "path");  // a whole block inside the query: its sum is used as it is
        auto [lo_k, hi_k] = block(k);
        values_.range("block", lo_k, hi_k);
        total += blocks_.get(k);
      }
      total += add_values(last, block(last).first, hi);
    }
    values_.range("block", 0, -1);
    t_.set("sum", total);
    return total;
  }

  // Set values[index]: its block's sum changes by the difference.
  void update(int index, int value) {
    clear_marks();
    values_.range("query", 0, -1);
    int old = values_.get(index);
    values_.set(index, value);
    int k = index / size_;
    mark(k, "active");
    int block_sum = blocks_.get(k);
    blocks_.set(k, block_sum + value - old);
  }

  // The values, untraced.
  const std::vector<int>& to_vector() const { return values_.to_vector(); }

 private:
  static int block_size(int n) {
    int size = 1;
    while (size * size < n) ++size;
    return size;
  }

  // Each block's sum, one block at a time.
  void build() {
    t_.note("Cut " + std::to_string(n_) + " values into blocks of " + std::to_string(size_) + ", and add up each block");
    for (int k = 0; k < count_; ++k) {
      auto [lo, hi] = block(k);
      values_.range("block", lo, hi);
      int total = 0;
      for (int i = lo; i <= hi; ++i) {
        total += values_.get(i);
      }
      blocks_.set(k, total);
    }
    values_.range("block", 0, -1);
  }

  // The first and last positions of block k.
  std::pair<int, int> block(int k) const { return {k * size_, std::min((k + 1) * size_, n_) - 1}; }

  // Part of block k is in the query: add up just those values.
  int add_values(int k, int lo, int hi) {
    mark(k, "active");
    values_.range("block", lo, hi);
    int total = 0;
    for (int i = lo; i <= hi; ++i) {
      total += values_.get(i);
    }
    return total;
  }

  void mark(int k, const std::string& state) {
    blocks_.mark(k, state);
    marked_.push_back(k);
  }

  void clear_marks() {
    for (int k : marked_) {
      blocks_.mark(k, "idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  int n_;
  int size_;
  int count_;
  TracedArray values_;
  TracedArray blocks_;
  std::vector<int> marked_;  // blocks the last operation marked
};

void apply(SqrtDecomposition& blocks, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "range_sum") {
    blocks.range_sum(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
  } else if (name == "update") {
    blocks.update(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
  }
}

void run(const Json& input, Tracer& t) {
  SqrtDecomposition blocks(t, input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    apply(blocks, operation);
  }
}

ALGOVIZ_TOPIC("trees/sqrt-decomposition", run)

}  // namespace
