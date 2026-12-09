// A Fenwick tree (binary indexed tree): prefix sums and point updates in O(log n), in one plain array.
#include <string>
#include <string_view>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// i written in binary, with leading zeros up to `digits` digits.
std::string binary(int i, int digits) {
  std::string text;
  for (int bit = digits - 1; bit >= 0; --bit) {
    text += ((i >> bit) & 1) != 0 ? '1' : '0';
  }
  return text;
}

// Prefix sums over values[1..n], with point updates. Index 0 is not used.
//
// tree[i] holds the sum of a block of values that ends at i. The block is as long as the
// lowest set bit of i is worth, `i & -i`: tree[6] covers values[5..6], tree[8] covers values[1..8].
class FenwickTree {
 public:
  FenwickTree(Tracer& t, const std::vector<int>& values)
      : t_(t),
        n_(static_cast<int>(values.size())),
        digits_(digits_for(n_)),
        values_(t.array("values", one_based(values))),
        tree_(t.array("tree", std::vector<int>(values.size() + 1, 0))) {
    values_.mark(0, "rejected");
    tree_.mark(0, "rejected");
    build();
  }

  // The sum of values[1..i].
  int prefix_sum(int i) {
    clear_marks();
    values_.range("query", 1, i);
    query_shown_ = true;
    int total = prefix(i, "path");
    t_.set("sum", total);
    return total;
  }

  // The sum of values[lo..hi]: the prefix sum up to hi, less the prefix sum up to lo - 1.
  int range_sum(int lo, int hi) {
    clear_marks();
    values_.range("query", lo, hi);
    query_shown_ = true;
    int upper = prefix(hi, "path");
    int lower = prefix(lo - 1, "rejected");
    t_.set("sum", std::to_string(upper) + " - " + std::to_string(lower) + " = " + std::to_string(upper - lower));
    return upper - lower;
  }

  // Add delta to values[i], and to every tree cell whose block contains i.
  void add(int i, int delta) {
    clear_marks();
    if (query_shown_) {
      values_.range("query", 0, -1);
      query_shown_ = false;
    }
    values_.set(i, values_.get(i) + delta);
    while (i <= n_) {
      show_block(i);
      tree_.set(i, tree_.get(i) + delta);
      mark(i, "active");
      i += i & -i;  // add the lowest set bit: the next longer block that contains this one
    }
  }

  // The values, without the unused slot 0, untraced.
  std::vector<int> to_vector() const {
    return std::vector<int>(values_.to_vector().begin() + 1, values_.to_vector().end());
  }

 private:
  // The number of binary digits needed to write any index up to n.
  static int digits_for(int n) {
    int digits = 1;
    while ((1 << digits) <= n) {
      ++digits;
    }
    return digits;
  }

  // The values moved up one place, so that the first one is at index 1.
  static std::vector<int> one_based(const std::vector<int>& values) {
    std::vector<int> shifted{0};
    shifted.insert(shifted.end(), values.begin(), values.end());
    return shifted;
  }

  // Start every cell with its own value, then add each finished cell into the next cell that covers it.
  void build() {
    t_.note("Build: every cell starts with its own value");
    for (int i = 1; i <= n_; ++i) {
      tree_.set(i, values_.get(i));
    }
    t_.note("Then each cell, in order, is added into the next longer block that contains it");
    for (int i = 1; i <= n_; ++i) {
      show_block(i);
      int parent = i + (i & -i);
      if (parent <= n_) {
        int block_sum = tree_.get(i);
        tree_.set(parent, tree_.get(parent) + block_sum);
      }
    }
  }

  // Add up the blocks that tile values[1..i], from the one ending at i back to the start.
  int prefix(int i, std::string_view state) {
    int total = 0;
    while (i > 0) {
      show_block(i);
      total += tree_.get(i);
      mark(i, state);
      i -= i & -i;  // drop the lowest set bit: the block that ends where this one begins
    }
    return total;
  }

  // Show i in binary and the block of values that tree[i] covers.
  void show_block(int i) {
    int low = i & -i;
    t_.set("i", std::to_string(i) + " (binary " + binary(i, digits_) + "), lowest set bit " + std::to_string(low));
    values_.range("block", i - low + 1, i);
  }

  void mark(int i, std::string_view state) {
    tree_.mark(i, state);
    marked_.push_back(i);
  }

  // Remove the marks the previous operation left on the tree.
  void clear_marks() {
    for (int i : marked_) {
      tree_.mark(i, "idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  int n_;
  int digits_;
  TracedArray values_;
  TracedArray tree_;
  std::vector<int> marked_;  // tree cells the last operation marked
  bool query_shown_ = false;
};

void apply(FenwickTree& tree, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "prefix_sum") {
    tree.prefix_sum(static_cast<int>(operation[1].as_int()));
  } else if (name == "range_sum") {
    tree.range_sum(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
  } else if (name == "add") {
    tree.add(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()));
  }
}

void run(const Json& input, Tracer& t) {
  FenwickTree tree(t, input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    apply(tree, operation);
  }
}

ALGOVIZ_TOPIC("trees/fenwick-tree", run)

}  // namespace
