// A rope: a long string kept as a binary tree of short pieces, so that joining two strings,
// cutting one in two, inserting and deleting move a few links instead of copying the text.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A string as a tree. A leaf holds a piece of the text; its value is the piece's length.
//
// Every other node has two children, and its value is its weight: the number of characters
// under its left child. The tree is not rebalanced.
class Rope {
 public:
  Rope(Tracer& t, const std::vector<std::string>& pieces) : t_(&t), nodes_(t.nodes("rope", "tree")) {
    root_ = build(pieces, 0, static_cast<int>(pieces.size()));
    nodes_.pointer("root", root_);
  }

  // The character at position i, counting from 0. The position must exist.
  char index(int i) {
    TracedNode* node = root_;
    t_->set("i", i);
    nodes_.pointer("cur", node);
    while (node->left() != nullptr) {
      int weight = node->value();
      if (i < weight) {
        node = node->left();
      } else {
        i -= weight;  // skip the whole left subtree
        t_->set("i", i);
        node = node->right();
      }
      nodes_.pointer("cur", node);
    }
    char letter = text_[node->id()][i];
    nodes_.drop("cur");
    return letter;
  }

  // Join a second rope, built from `pieces`, to the end of this one.
  void concat(const std::vector<std::string>& pieces) {
    TracedNode* other = build(pieces, 0, static_cast<int>(pieces.size()));
    if (other != nullptr) {
      nodes_.pointer("tail", other);
      join(other);
      nodes_.drop("tail");
    }
  }

  // Cut the rope after its first i characters. It keeps those; the rest is returned as a tree of its own.
  TracedNode* split(int i) {
    TracedNode* tail = cut(i);
    if (tail != nullptr) {
      nodes_.pointer("tail", tail);
    }
    return tail;
  }

  // Throw away a tree that `split` returned.
  void discard(TracedNode* tail) {
    if (tail != nullptr) {
      nodes_.drop("tail");
      release(tail);
    }
  }

  // Put a piece of text, not empty, in before position i: one split and two concatenations.
  void insert(int i, const std::string& piece) {
    TracedNode* tail = split(i);
    TracedNode* leaf = make_leaf(piece);
    join(leaf);
    if (tail != nullptr) {
      join(tail);
      nodes_.drop("tail");
    }
  }

  // Remove the characters from position i up to but not including j: two splits and one concatenation.
  void remove(int i, int j) {
    TracedNode* tail = split(j);
    TracedNode* middle = cut(i);
    release(middle);
    if (tail != nullptr) {
      join(tail);
      nodes_.drop("tail");
    }
  }

  // The text under a node, read off its leaves from left to right. Untraced.
  std::string string_under(TracedNode* node) const {
    if (node == nullptr) {
      return "";
    }
    if (node->left() == nullptr) {
      return text_[node->id()];
    }
    return string_under(node->left()) + string_under(node->right());
  }

  // The whole text. Untraced.
  std::string to_string() const { return string_under(root_); }

 private:
  // A new leaf holding a piece of text.
  TracedNode* make_leaf(const std::string& piece) {
    TracedNode* node = nodes_.create(static_cast<int>(piece.size()), piece);
    if (static_cast<int>(text_.size()) <= node->id()) {
      text_.resize(static_cast<std::size_t>(node->id()) + 1);
    }
    text_[node->id()] = piece;
    return node;
  }

  // A balanced tree over pieces[lo, hi), or nullptr if there are none.
  TracedNode* build(const std::vector<std::string>& pieces, int lo, int hi) {
    if (lo == hi) {
      return nullptr;
    }
    if (hi - lo == 1) {
      return make_leaf(pieces[lo]);
    }
    int mid = (lo + hi) / 2;
    TracedNode* left = build(pieces, lo, mid);
    TracedNode* right = build(pieces, mid, hi);
    int weight = length(left);
    TracedNode* node = nodes_.create(weight);
    node->set_left(left);
    node->set_right(right);
    return node;
  }

  // How many characters are under a node: its own value plus those of the nodes down its right side.
  int length(TracedNode* node) {
    int total = 0;
    while (node != nullptr) {
      total += node->value();  // a weight counts the left subtree, so only the right one is still to add
      node = node->right();
    }
    return total;
  }

  // Concatenate: one new root above this rope and the tree `other`. No text is copied.
  void join(TracedNode* other) {
    if (other == nullptr) {
      return;
    }
    if (root_ == nullptr) {
      root_ = other;
      nodes_.pointer("root", root_);
      return;
    }
    int weight = length(root_);
    TracedNode* node = nodes_.create(weight);
    nodes_.pointer("root", node);
    node->set_left(root_);
    node->set_right(other);
    root_ = node;
  }

  // Split, without showing where the second tree is.
  TracedNode* cut(int i) {
    auto [first, second] = split_under(root_, i);
    if (first != root_) {
      root_ = first;
      nodes_.pointer("root", root_);
    }
    return second;
  }

  // Cut the tree under `node` after its first i characters: (the part before, the part after).
  std::pair<TracedNode*, TracedNode*> split_under(TracedNode* node, int i) {
    if (node == nullptr || i == 0) {
      return {nullptr, node};
    }
    if (node->left() == nullptr) {
      std::string piece = text_[node->id()];
      if (i == static_cast<int>(piece.size())) {
        return {node, nullptr};
      }
      // The cut falls inside this piece: two shorter leaves replace it.
      TracedNode* first = make_leaf(piece.substr(0, static_cast<std::size_t>(i)));
      TracedNode* second = make_leaf(piece.substr(static_cast<std::size_t>(i)));
      nodes_.free(node);
      return {first, second};
    }
    int weight = node->value();
    if (i < weight) {
      // The cut is in the left subtree: this node keeps what is after the cut.
      auto [first, second] = split_under(node->left(), i);
      if (node->left() != second) {
        node->set_left(second);
      }
      node->set_value(weight - i);
      return {first, node};
    }
    if (i == weight) {
      // The cut falls exactly between the two subtrees: this node is not needed any more.
      TracedNode* first = node->left();
      TracedNode* second = node->right();
      nodes_.free(node);
      return {first, second};
    }
    // The cut is in the right subtree: this node keeps what is before the cut.
    auto [first, second] = split_under(node->right(), i - weight);
    if (second != nullptr && node->right() != first) {
      node->set_right(first);
    }
    return {node, second};
  }

  // Free every node of a tree that has been cut off.
  void release(TracedNode* node) {
    if (node == nullptr) {
      return;
    }
    release(node->left());
    release(node->right());
    nodes_.free(node);
  }

  Tracer* t_;
  TracedNodes nodes_;
  std::vector<std::string> text_;  // text_[id] is the piece held by leaf number id
  TracedNode* root_ = nullptr;
};

std::vector<std::string> strings_of(const Json& list) {
  std::vector<std::string> strings;
  for (const Json& item : list.as_array()) {
    strings.push_back(item.as_string());
  }
  return strings;
}

void run(const Json& input, Tracer& t) {
  Rope rope(t, strings_of(input["pieces"]));
  t.set("text", rope.to_string());
  TracedNode* cut_off = nullptr;  // what the last split cut off: shown until the next operation
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    rope.discard(cut_off);
    cut_off = nullptr;
    if (name == "index") {
      int i = static_cast<int>(operation[1].as_int());
      char letter = rope.index(i);
      t.note("Character " + std::to_string(i) + " is \"" + std::string(1, letter) + "\"");
    } else if (name == "concat") {
      rope.concat(strings_of(operation[1]));
      t.set("text", rope.to_string());
    } else if (name == "split") {
      int i = static_cast<int>(operation[1].as_int());
      cut_off = rope.split(i);
      t.set("text", rope.to_string());
      t.note("Split after " + std::to_string(i) + " characters: \"" + rope.to_string() + "\" and \"" +
             rope.string_under(cut_off) + "\"");
    } else if (name == "insert") {
      int i = static_cast<int>(operation[1].as_int());
      const std::string& piece = operation[2].as_string();
      t.note("Insert \"" + piece + "\" before character " + std::to_string(i) +
             ": split there, then join on the piece and the rest");
      rope.insert(i, piece);
      t.set("text", rope.to_string());
    } else if (name == "delete") {
      int i = static_cast<int>(operation[1].as_int());
      int j = static_cast<int>(operation[2].as_int());
      t.note("Delete characters " + std::to_string(i) + " up to " + std::to_string(j) +
             ": split at both ends, then join the outer parts");
      rope.remove(i, j);
      t.set("text", rope.to_string());
    }
  }
}

ALGOVIZ_TOPIC("linear/rope", run)

}  // namespace
