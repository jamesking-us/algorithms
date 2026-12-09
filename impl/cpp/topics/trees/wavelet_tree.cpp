// A wavelet tree: one bit per value per level says which half of the alphabet the value is in, and counting bits answers rank and k-th smallest queries on any range in O(log sigma).
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// 1st, 2nd, 3rd, 4th, ..., 11th, 12th, 13th, ..., 21st.
std::string ordinal(int k) {
  if (k % 100 >= 11 && k % 100 <= 13) return std::to_string(k) + "th";
  switch (k % 10) {
    case 1:
      return std::to_string(k) + "st";
    case 2:
      return std::to_string(k) + "nd";
    case 3:
      return std::to_string(k) + "rd";
    default:
      return std::to_string(k) + "th";
  }
}

std::vector<std::string> row_labels(int levels) {
  std::vector<std::string> rows;
  for (int d = 0; d < levels; ++d) {
    const std::string number = std::to_string(d);
    rows.push_back("level " + number);
    rows.push_back("bits " + number);
    rows.push_back("ones " + number);
  }
  rows.push_back("level " + std::to_string(levels));
  return rows;
}

std::vector<std::string> column_labels(int n) {
  std::vector<std::string> cols;
  for (int i = 0; i <= n; ++i) cols.push_back(std::to_string(i));
  return cols;
}

// A wavelet tree over values in 0..sigma-1, sigma a power of two, stored level by level.
//
// Level 0 is the sequence. A node splits its values by one bit, the most significant first:
// bit 0 sends a value to the left child, bit 1 to the right, keeping their order. Laid out
// level by level, every node is a contiguous stretch of its level, with the left child's
// values first. Row "bits d" holds each value's bit at level d, and "ones d" counts the ones
// in "bits d" before each position, so that the ones in any stretch take two reads.
class WaveletTree {
 public:
  WaveletTree(Tracer& t, int sigma, const std::vector<int>& values)
      : t_(t),
        n_(static_cast<int>(values.size())),
        levels_(levels_for(sigma)),
        table_(t.table("levels", row_labels(levels_), column_labels(n_))) {
    build(values);
  }

  // The k-th smallest (k from 1) of values[lo..hi]: go left if the range has at least k zeros.
  int kth_smallest(int lo, int hi, int k) {
    clear_marks();
    t_.note("The " + ordinal(k) + " smallest of positions " + std::to_string(lo) + " to " + std::to_string(hi));
    int l = lo;
    int r = hi + 1;  // the range, as positions start <= l <= r <= end in the current node
    int start = 0;
    int end = n_;
    int value = 0;
    for (int d = 0; d < levels_; ++d) {
      mark_range(d, l, r, "active");
      int ones_start = table_.get(ones(d), start);
      int ones_l = table_.get(ones(d), l);
      int ones_r = table_.get(ones(d), r);
      int ones_end = table_.get(ones(d), end);
      int zeros_here = (r - l) - (ones_r - ones_l);
      int zeros_node = (end - start) - (ones_end - ones_start);
      const std::string level = "Level " + std::to_string(d) + ": " + std::to_string(zeros_here) +
                                " of the range have bit 0, and k = " + std::to_string(k);
      if (k <= zeros_here) {
        t_.note(level + " ≤ " + std::to_string(zeros_here) + ": go left");
        l = start + (l - start) - (ones_l - ones_start);  // zeros before l in the node
        r = l + zeros_here;
        end = start + zeros_node;
      } else {
        t_.note(level + " > " + std::to_string(zeros_here) + ": skip them and go right");
        k -= zeros_here;  // the zeros are all smaller
        l = start + zeros_node + (ones_l - ones_start);  // ones before l in the node
        r = l + (ones_r - ones_l);
        start += zeros_node;
        value |= 1 << (levels_ - 1 - d);
      }
      t_.set("k", k);
    }
    mark_range(levels_, l, r, "path");
    t_.set("answer", value);
    return value;
  }

  // How many times c occurs in values[lo..hi]: follow c's bits down, keeping the part of the range that matches.
  int rank(int c, int lo, int hi) {
    clear_marks();
    t_.note("How many " + std::to_string(c) + "s in positions " + std::to_string(lo) + " to " + std::to_string(hi));
    int l = lo;
    int r = hi + 1;
    int start = 0;
    int end = n_;
    for (int d = 0; d < levels_; ++d) {
      mark_range(d, l, r, "active");
      int bit = (c >> (levels_ - 1 - d)) & 1;
      int ones_start = table_.get(ones(d), start);
      int ones_l = table_.get(ones(d), l);
      int ones_r = table_.get(ones(d), r);
      int ones_end = table_.get(ones(d), end);
      int zeros_node = (end - start) - (ones_end - ones_start);
      t_.note("Bit " + std::to_string(levels_ - 1 - d) + " of " + std::to_string(c) + " is " + std::to_string(bit) +
              ": keep the part of the range with bit " + std::to_string(bit));
      if (bit == 0) {
        l = start + (l - start) - (ones_l - ones_start);
        r = start + (r - start) - (ones_r - ones_start);
        end = start + zeros_node;
      } else {
        l = start + zeros_node + (ones_l - ones_start);
        r = start + zeros_node + (ones_r - ones_start);
        start += zeros_node;
      }
      t_.set("count", r - l);
    }
    mark_range(levels_, l, r, "path");
    t_.set("answer", r - l);
    return r - l;
  }

 private:
  static int levels_for(int sigma) {
    int levels = 0;
    while ((1 << levels) < sigma) ++levels;
    return levels;
  }

  static int level(int d) { return 3 * d; }
  static int bits(int d) { return 3 * d + 1; }
  static int ones(int d) { return 3 * d + 2; }

  void build(const std::vector<int>& values) {
    t_.note("Level 0 is the sequence itself");
    for (int i = 0; i < n_; ++i) {
      table_.set(level(0), i, values[i]);
    }
    std::vector<std::pair<int, int>> nodes = {{0, n_}};
    for (int d = 0; d < levels_; ++d) {
      int shift = levels_ - 1 - d;
      t_.note("Level " + std::to_string(d) + ": bit " + std::to_string(shift) + " of each value; 0 goes left, 1 goes right");
      table_.set(ones(d), 0, 0);
      int count = 0;
      for (int i = 0; i < n_; ++i) {
        int value = table_.get(level(d), i);
        int bit = (value >> shift) & 1;
        table_.set(bits(d), i, bit);
        count += bit;
        table_.set(ones(d), i + 1, count);
      }
      // Each node passes its 0s, then its 1s, to the next level, each group in its order.
      std::vector<std::pair<int, int>> children;
      for (auto [start, end] : nodes) {
        int at = start;
        for (int want = 0; want <= 1; ++want) {
          int first = at;
          for (int i = start; i < end; ++i) {
            if (table_.value(bits(d), i) == want) {
              table_.set(level(d + 1), at, table_.value(level(d), i));
              ++at;
            }
          }
          children.emplace_back(first, at);
        }
      }
      nodes = children;
    }
    t_.note("Level " + std::to_string(levels_) + " holds the values in sorted order");
  }

  // Mark positions l..r-1 of level d: where the query's values are at this level.
  void mark_range(int d, int l, int r, const std::string& state) {
    for (int i = l; i < r; ++i) {
      table_.mark(level(d), i, state);
      marked_.emplace_back(level(d), i);
    }
  }

  void clear_marks() {
    for (auto [row, col] : marked_) {
      table_.mark(row, col, "idle");
    }
    marked_.clear();
  }

  Tracer& t_;
  int n_;
  int levels_;
  TracedGrid table_;
  std::vector<std::pair<int, int>> marked_;  // cells the last query marked
};

void apply(WaveletTree& tree, const Json& operation) {
  const std::string& name = operation[0].as_string();
  if (name == "kth_smallest") {
    tree.kth_smallest(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()),
                      static_cast<int>(operation[3].as_int()));
  } else if (name == "rank") {
    tree.rank(static_cast<int>(operation[1].as_int()), static_cast<int>(operation[2].as_int()),
              static_cast<int>(operation[3].as_int()));
  }
}

void run(const Json& input, Tracer& t) {
  WaveletTree tree(t, static_cast<int>(input["sigma"].as_int()), input["values"].as_int_vector());
  for (const Json& operation : input["operations"].as_array()) {
    apply(tree, operation);
  }
}

ALGOVIZ_TOPIC("trees/wavelet-tree", run)

}  // namespace
