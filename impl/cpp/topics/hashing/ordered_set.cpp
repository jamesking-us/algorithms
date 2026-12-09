// An ordered set: a set that keeps its keys in order, so it can answer "what is the nearest key?".
#include <optional>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A set of integers kept in a binary search tree.
//
// A hash set can only say whether a key is present. This one can also find the smallest
// and largest keys, the nearest key on either side of a value, and every key in a range.
class OrderedSet {
 public:
  explicit OrderedSet(Tracer& t) : t_(&t), nodes_(t.nodes("tree", "tree")) {}

  // Add a key. Returns false if it was already there.
  bool add(int key) {
    tidy();
    if (root_ == nullptr) {
      root_ = nodes_.create(key);
      nodes_.pointer("root", root_);
      count_++;
      return true;
    }
    TracedNode* cur = root_;
    while (true) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key == here) {
        nodes_.drop("cur");
        return false;
      }
      if (key < here) {
        if (cur->left() == nullptr) {
          cur->set_left(nodes_.create(key));
          break;
        }
        cur = cur->left();
      } else {
        if (cur->right() == nullptr) {
          cur->set_right(nodes_.create(key));
          break;
        }
        cur = cur->right();
      }
    }
    nodes_.drop("cur");
    count_++;
    return true;
  }

  bool contains(int key) {
    tidy();
    TracedNode* cur = root_;
    bool found = false;
    while (cur != nullptr && !found) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (key == here) {
        found = true;
      } else if (key < here) {
        cur = cur->left();
      } else {
        cur = cur->right();
      }
    }
    if (root_ != nullptr) {
      nodes_.drop("cur");
    }
    return found;
  }

  // The smallest key: keep going left. Empty if the set is empty.
  std::optional<int> first() {
    tidy();
    if (root_ == nullptr) {
      return std::nullopt;
    }
    TracedNode* cur = root_;
    nodes_.pointer("cur", cur);
    while (cur->left() != nullptr) {
      cur = cur->left();
      nodes_.pointer("cur", cur);
    }
    int key = cur->value();
    nodes_.drop("cur");
    return key;
  }

  // The largest key: keep going right. Empty if the set is empty.
  std::optional<int> last() {
    tidy();
    if (root_ == nullptr) {
      return std::nullopt;
    }
    TracedNode* cur = root_;
    nodes_.pointer("cur", cur);
    while (cur->right() != nullptr) {
      cur = cur->right();
      nodes_.pointer("cur", cur);
    }
    int key = cur->value();
    nodes_.drop("cur");
    return key;
  }

  // The largest key that is x or smaller, or empty if every key is larger.
  std::optional<int> floor(int x) {
    tidy();
    TracedNode* best = nullptr;
    TracedNode* cur = root_;
    while (cur != nullptr) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (here > x) {
        cur = cur->left();  // too large, and so is everything to its right
      } else {
        // Small enough. Anything better is larger than this key, so it is to the right.
        best = cur;
        nodes_.pointer("best", best);
        best_shown_ = true;
        if (here == x) {
          break;
        }
        cur = cur->right();
      }
    }
    if (root_ != nullptr) {
      nodes_.drop("cur");
    }
    return best == nullptr ? std::nullopt : std::optional<int>(best->peek());
  }

  // The smallest key that is x or larger, or empty if every key is smaller.
  std::optional<int> ceiling(int x) {
    tidy();
    TracedNode* best = nullptr;
    TracedNode* cur = root_;
    while (cur != nullptr) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      if (here < x) {
        cur = cur->right();  // too small, and so is everything to its left
      } else {
        // Large enough. Anything better is smaller than this key, so it is to the left.
        best = cur;
        nodes_.pointer("best", best);
        best_shown_ = true;
        if (here == x) {
          break;
        }
        cur = cur->left();
      }
    }
    if (root_ != nullptr) {
      nodes_.drop("cur");
    }
    return best == nullptr ? std::nullopt : std::optional<int>(best->peek());
  }

  // Append every key from low to high, in increasing order, to the output.
  void range(int low, int high, TracedList& out) {
    tidy();
    collect(root_, low, high, out);
  }

 private:
  // Take down what the previous query left on screen.
  void tidy() {
    if (best_shown_) {
      nodes_.drop("best");
      best_shown_ = false;
    }
    for (TracedNode* node : shown_) {
      node->mark("idle");
    }
    shown_.clear();
  }

  void collect(TracedNode* node, int low, int high, TracedList& out) {
    if (node == nullptr) {
      return;
    }
    t_->enter("collect", {{"node", node->peek()}});
    int here = node->value();
    if (low < here) {
      collect(node->left(), low, high, out);  // the left subtree may hold keys in the range
    }
    if (low <= here && here <= high) {
      out.append(here);
      node->mark("path");
      shown_.push_back(node);
    }
    if (here < high) {
      collect(node->right(), low, high, out);  // and so may the right
    }
    t_->exit();
  }

  Tracer* t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  int count_ = 0;
  std::vector<TracedNode*> shown_;  // nodes marked by the last range query
  bool best_shown_ = false;
};

void run(const Json& input, Tracer& t) {
  OrderedSet keys(t);
  std::optional<TracedList> result;
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    if (name == "add") {
      keys.add(static_cast<int>(operation[1].as_int()));
    } else if (name == "contains") {
      keys.contains(static_cast<int>(operation[1].as_int()));
    } else if (name == "first") {
      std::optional<int> key = keys.first();
      t.note(key ? "The smallest key is " + std::to_string(*key) : "The set is empty");
    } else if (name == "last") {
      std::optional<int> key = keys.last();
      t.note(key ? "The largest key is " + std::to_string(*key) : "The set is empty");
    } else if (name == "floor") {
      int x = static_cast<int>(operation[1].as_int());
      std::optional<int> key = keys.floor(x);
      t.note(key ? "The largest key that is " + std::to_string(x) + " or smaller is " + std::to_string(*key)
                 : "No key is " + std::to_string(x) + " or smaller");
    } else if (name == "ceiling") {
      int x = static_cast<int>(operation[1].as_int());
      std::optional<int> key = keys.ceiling(x);
      t.note(key ? "The smallest key that is " + std::to_string(x) + " or larger is " + std::to_string(*key)
                 : "No key is " + std::to_string(x) + " or larger");
    } else if (name == "range") {
      if (!result) {
        result.emplace(t.list("result"));
      }
      int low = static_cast<int>(operation[1].as_int());
      int high = static_cast<int>(operation[2].as_int());
      keys.range(low, high, *result);
    }
  }
}

ALGOVIZ_TOPIC("hashing/ordered-set", run)

}  // namespace
