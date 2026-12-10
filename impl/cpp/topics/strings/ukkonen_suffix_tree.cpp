// Ukkonen's algorithm: build the suffix tree of a text online, one character at a time, in O(n).
#include <map>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kRoot = 0;

// A compressed trie of every suffix of the text. Each link carries a piece of the text, kept
// as two positions: `start`, and `stop` for an internal node or the global end for a leaf.
//
// The active point (node, edge, length) is where the next suffix to be added ends: `length`
// characters down the link out of `node` that begins with the character at position `edge`.
// `remainder` counts the suffixes still waiting to be added.
class SuffixTree {
 public:
  SuffixTree(TracedText& text, Tracer& t) : text_(text), s_(text.str()), t_(t), tree_(t.nodes("suffix tree", "tree")) {
    new_node(-1, -1, false, "R");
  }

  TracedNodes& tree() { return tree_; }
  TracedNode* visual(int v) const { return visual_[static_cast<std::size_t>(v)]; }
  const std::vector<int>& leaves() const { return leaves_; }
  int remainder() const { return remainder_; }

  void show_active() {
    std::string edge = active_length_ > 0 ? std::string(1, s_[static_cast<std::size_t>(active_edge_)]) : "-";
    tree_.pointer("active", visual(active_node_));
    t_.set("active point", "(" + names_[static_cast<std::size_t>(active_node_)] + ", " + edge + ", " +
                               std::to_string(active_length_) + ")");
  }

  // Phase i: add every suffix that ends with the character at position i.
  void extend(int i) {
    end_ = i;  // rule 1: every leaf grows by one character, and no leaf is visited
    redraw_leaves();
    remainder_++;
    show_remainder(i);
    int last_new = -1;  // the internal node made last in this phase, waiting for its suffix link
    while (remainder_ > 0) {
      if (active_length_ == 0) active_edge_ = i;
      char c = text_.get(active_edge_);
      std::map<char, int>& out = children_[static_cast<std::size_t>(active_node_)];
      auto found = out.find(c);
      if (found == out.end()) {
        // Rule 2: nothing leaves the active node with this character. Hang a new leaf there.
        new_leaf(active_node_, i);
        if (last_new >= 0) {
          set_link(last_new, active_node_);
          last_new = -1;
        }
      } else {
        int next = found->second;
        int length = edge_length(next);
        if (active_length_ >= length) {
          // The active point lies beyond this link: walk down to the node at its end and try again.
          active_edge_ += length;
          active_length_ -= length;
          active_node_ = next;
          show_active();
          continue;
        }
        if (text_.equal(start_[static_cast<std::size_t>(next)] + active_length_, text_, i)) {
          // Rule 3: the suffix is already in the tree. So are all shorter ones: the phase ends.
          if (last_new >= 0) {
            set_link(last_new, active_node_);
            last_new = -1;
          }
          active_length_++;
          show_active();
          t_.note("'" + std::string(1, s_[static_cast<std::size_t>(i)]) +
                  "' already follows the active point: rule 3, the phase ends with " + std::to_string(remainder_) +
                  " suffix" + (remainder_ > 1 ? "es" : "") + " still to add");
          break;
        }
        // Rule 2 inside a link: split it at the active point and hang a new leaf from the new node.
        int middle = split(next);
        new_leaf(middle, i);
        if (last_new >= 0) set_link(last_new, middle);
        last_new = middle;
      }
      remainder_--;
      show_remainder(i);
      if (active_node_ == kRoot && active_length_ > 0) {
        active_length_--;  // the next suffix is one character shorter: drop its first character
        active_edge_ = i - remainder_ + 1;
      } else if (active_node_ != kRoot) {
        active_node_ = link_[static_cast<std::size_t>(active_node_)];  // the same place for the next shorter suffix
      }
      show_active();
    }
  }

 private:
  int new_node(int start, int stop, bool leaf, const std::string& name) {
    int v = static_cast<int>(start_.size());
    start_.push_back(start);
    stop_.push_back(stop);
    is_leaf_.push_back(leaf);
    link_.push_back(kRoot);
    parent_.push_back(-1);
    children_.emplace_back();
    drawn_.emplace_back();
    names_.push_back(name);
    visual_.push_back(tree_.create(v, name));
    return v;
  }

  int last(int v) const { return is_leaf_[static_cast<std::size_t>(v)] ? end_ : stop_[static_cast<std::size_t>(v)]; }

  int edge_length(int v) const { return last(v) - start_[static_cast<std::size_t>(v)] + 1; }

  // Make v the child of `above` on the link that begins with v's first character, and draw that link.
  void hang(int above, int v) {
    std::size_t at = static_cast<std::size_t>(v);
    std::string label = s_.substr(static_cast<std::size_t>(start_[at]), static_cast<std::size_t>(edge_length(v)));
    children_[static_cast<std::size_t>(above)][label[0]] = v;
    visual(above)->set_child(label, visual(v));
    if (parent_[at] == above && !drawn_[at].empty() && drawn_[at] != label) {
      visual(above)->set_child(drawn_[at], nullptr);  // the old drawing of the same link
    }
    parent_[at] = above;
    drawn_[at] = label;
  }

  void set_link(int v, int target) {
    link_[static_cast<std::size_t>(v)] = target;
    visual(v)->note("→" + names_[static_cast<std::size_t>(target)]);
  }

  void show_remainder(int i) {
    t_.set("remainder", remainder_);
    text_.range("remainder", i - remainder_ + 1, i);
  }

  int new_leaf(int above, int i) {
    int leaf = new_node(i, -1, true, std::to_string(i - remainder_ + 1));  // named by the suffix it ends
    leaves_.push_back(leaf);
    hang(above, leaf);
    return leaf;
  }

  // Put a new internal node on the link to `next`, `active_length` characters down.
  int split(int next) {
    int above = active_node_;
    std::string old = drawn_[static_cast<std::size_t>(next)];
    t_.note("Split the link \"" + old + "\" after \"" + old.substr(0, static_cast<std::size_t>(active_length_)) + "\"");
    int start = start_[static_cast<std::size_t>(next)];
    int middle = new_node(start, start + active_length_ - 1, false, std::string(1, static_cast<char>('A' + internal_)));
    internal_++;
    hang(above, middle);
    start_[static_cast<std::size_t>(next)] += active_length_;
    hang(middle, next);
    visual(above)->set_child(old, nullptr);
    return middle;
  }

  // Only the drawing: each leaf's link ends at the global end, so in memory nothing changes.
  void redraw_leaves() {
    for (int leaf : leaves_) hang(parent_[static_cast<std::size_t>(leaf)], leaf);
  }

  TracedText& text_;
  std::string s_;
  Tracer& t_;
  TracedNodes tree_;
  std::vector<int> start_;
  std::vector<int> stop_;  // the last position of an internal node's link; unused for a leaf
  std::vector<bool> is_leaf_;
  std::vector<int> link_;  // the suffix link of an internal node
  std::vector<int> parent_;
  std::vector<std::map<char, int>> children_;  // by first character of the link
  std::vector<std::string> drawn_;  // the label the link from the parent is drawn with
  std::vector<TracedNode*> visual_;
  std::vector<std::string> names_;
  std::vector<int> leaves_;  // in the order made
  int end_ = -1;  // the global end: every leaf's link runs to here
  int internal_ = 0;  // internal nodes made so far, named A, B, C...
  int active_node_ = kRoot;
  int active_edge_ = 0;
  int active_length_ = 0;
  int remainder_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Leaf");
  TracedText text = t.text("text", input["text"].as_string());
  SuffixTree tree(text, t);
  tree.tree().pointer("root", tree.visual(kRoot));
  tree.show_active();
  for (int i = 0; i < text.size(); i++) {
    text.pointer("i", i);
    t.set("end", i);
    tree.extend(i);
  }
  text.pointer("i", -1);
  if (tree.remainder() > 0) {  // only when the text does not end with a unique character
    text.range("remainder", 0, -1);
  }
  for (int leaf : tree.leaves()) tree.visual(leaf)->mark("done");
  t.note(std::to_string(tree.leaves().size()) +
         " leaves, one for each suffix, and the $ keeps every suffix from ending inside another");
}

ALGOVIZ_TOPIC("strings/ukkonen-suffix-tree", run)

}  // namespace
