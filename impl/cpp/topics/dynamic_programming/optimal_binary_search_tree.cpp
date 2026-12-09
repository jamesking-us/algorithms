// Optimal binary search tree: the search tree that makes the fewest comparisons when some keys are wanted more often.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::vector<std::string> labels(const std::vector<int>& keys) {
  std::vector<std::string> out;
  for (int key : keys) out.push_back(std::to_string(key));
  return out;
}

// The best search tree for keys in increasing order, where key k is searched for frequencies[k] times.
//
// The cost of a tree is the number of comparisons all those searches make together: a key at depth d,
// counting the root as depth 1, costs d comparisons each time it is looked up.
class OptimalSearchTree {
 public:
  OptimalSearchTree(std::vector<int> keys, std::vector<int> frequencies, Tracer& t)
      : keys_(std::move(keys)),
        frequencies_(std::move(frequencies)),
        t_(t),
        cost_(t.table("cost", labels(keys_), labels(keys_))),  // cost[i][j]: the best tree for keys i..j
        roots_(t.table("root", labels(keys_), labels(keys_))),  // the key at the root of that tree
        root_(keys_.size(), std::vector<int>(keys_.size(), 0)),  // the same root, as a position among the keys
        tree_(t.nodes("tree", "tree")) {}

  // Fill both tables, shortest ranges first, and return the cost of the best tree for all the keys.
  int fill() {
    const int n = static_cast<int>(keys_.size());
    if (n == 0) {
      return 0;
    }
    std::vector<int> before(n + 1, 0);  // before[k]: the frequencies of the first k keys added up
    for (int k = 0; k < n; k++) {
      before[k + 1] = before[k] + frequencies_[k];
      cost_.set(k, k, frequencies_[k]);  // one key: it is the root, one comparison per search
      roots_.set(k, k, keys_[k]);
      root_[k][k] = k;
    }

    for (int length = 2; length <= n; length++) {
      t_.set("range length", length);
      for (int i = 0; i + length <= n; i++) {
        const int j = i + length - 1;
        int best = -1;
        for (int r = i; r <= j; r++) {  // try each key of the range as the root
          const int left = r > i ? cost_.get(i, r - 1) : 0;
          const int right = r < j ? cost_.get(r + 1, j) : 0;
          if (best == -1 || left + right < best) {  // on a tie the smaller key stays
            best = left + right;
            root_[i][j] = r;
          }
        }
        // Under a root, every key of the range is one level deeper: one more comparison per search.
        cost_.set(i, j, best + before[j + 1] - before[i]);
        roots_.set(i, j, keys_[root_[i][j]]);
      }
    }
    t_.set("comparisons", cost_.value(0, n - 1));
    return cost_.value(0, n - 1);
  }

  // Hang the best tree for keys i..j under `parent`: its root first, then the two sides of the root.
  void grow(int i, int j, TracedNode* parent = nullptr) {
    if (i > j) {
      return;
    }
    const int r = root_[i][j];
    roots_.mark(i, j, "path");
    TracedNode* node = tree_.create(keys_[r]);
    node->note("×" + std::to_string(frequencies_[r]));
    if (parent == nullptr) {
      tree_.pointer("root", node);
    } else if (keys_[r] < parent->peek()) {
      parent->set_left(node);
    } else {
      parent->set_right(node);
    }
    grow(i, r - 1, node);
    grow(r + 1, j, node);
  }

 private:
  std::vector<int> keys_;
  std::vector<int> frequencies_;
  Tracer& t_;
  TracedGrid cost_;
  TracedGrid roots_;
  std::vector<std::vector<int>> root_;
  TracedNodes tree_;
};

void run(const Json& input, Tracer& t) {
  OptimalSearchTree best(input["keys"].as_int_vector(), input["frequencies"].as_int_vector(), t);
  best.fill();
  best.grow(0, static_cast<int>(input["keys"].size()) - 1);
}

ALGOVIZ_TOPIC("dynamic-programming/optimal-binary-search-tree", run)

}  // namespace
