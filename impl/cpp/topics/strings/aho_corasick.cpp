// Aho-Corasick: find every occurrence of several patterns in one pass over a text.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string kAlphabet = "abcdefghijklmnopqrstuvwxyz";

// A trie of the patterns with a failure link at every node.
//
// The patterns are distinct, non-empty strings of lowercase letters. A node stands for the
// string spelled on the way down to it, and its failure link leads to the node for the
// longest proper suffix of that string that is also in the trie.
class Automaton {
 public:
  Automaton(const std::vector<std::string>& patterns, Tracer& t)
      : t_(t), patterns_(patterns), nodes_(t.nodes("trie", "tree")) {
    root_ = create("·", "");
    for (int index = 0; index < static_cast<int>(patterns.size()); index++) {
      insert(index, patterns[index]);
    }
    link();
  }

  // Every occurrence in the text, as (start position, index of the pattern), in the order found.
  std::vector<std::pair<int, int>> find_all(TracedText& text) {
    std::vector<std::pair<int, int>> found;
    std::string shown;
    TracedNode* cur = root_;
    nodes_.pointer("cur", cur);
    for (int i = 0; i < text.size(); i++) {
      text.pointer("i", i);
      std::string letter(1, text.get(i));
      cur = step(cur, letter, "cur");
      // Every pattern that ends here is a suffix of what cur spells: cur itself, then the output links.
      TracedNode* hit = ends_[cur->id()] >= 0 ? cur : output_[cur->id()];
      while (hit != nullptr) {
        const std::string& pattern = patterns_[ends_[hit->id()]];
        int start = i - static_cast<int>(pattern.size()) + 1;
        found.emplace_back(start, ends_[hit->id()]);
        if (!shown.empty()) shown += ", ";
        shown += pattern + " at " + std::to_string(start);
        nodes_.pointer("hit", hit);
        text.range("match", start, i);
        t_.set("matches", shown);
        hit = output_[hit->id()];
      }
      if (ends_[cur->id()] >= 0 || output_[cur->id()] != nullptr) {
        nodes_.drop("hit");
      }
    }
    return found;
  }

 private:
  TracedNode* create(const std::string& label, const std::string& spelled) {
    TracedNode* node = nodes_.create(0, label);
    spelled_.push_back(spelled);
    ends_.push_back(-1);
    fail_.push_back(nullptr);
    output_.push_back(nullptr);
    return node;
  }

  // Add one pattern to the trie, as in any trie.
  void insert(int index, const std::string& pattern) {
    t_.note("Insert \"" + pattern + "\"");
    TracedNode* cur = root_;
    nodes_.pointer("cur", cur);
    for (char ch : pattern) {
      std::string letter(1, ch);
      TracedNode* child = cur->child(letter);
      if (child == nullptr) {
        child = create(letter, spelled_[cur->id()] + letter);
        cur->set_child(letter, child);
      }
      cur = child;
      nodes_.pointer("cur", cur);
    }
    ends_[cur->id()] = index;
    cur->mark("done");
  }

  // Give every node its failure link, level by level, so that shorter strings come first.
  void link() {
    t_.note("Failure links, level by level. A node with no note falls back to the root");
    std::vector<TracedNode*> queue = {root_};
    for (std::size_t head = 0; head < queue.size(); head++) {
      TracedNode* node = queue[head];
      for (char ch : kAlphabet) {
        std::string letter(1, ch);
        TracedNode* child = node->child(letter);
        if (child == nullptr) continue;
        nodes_.pointer("cur", child);
        TracedNode* target;
        if (node == root_) {
          target = root_;  // one letter has no proper suffix but the empty string
          nodes_.pointer("fall", target);
        } else {
          // The child's string is the parent's plus a letter, so its suffixes are the
          // parent's suffixes plus that letter: start from the parent's failure link.
          nodes_.pointer("fall", fail_[node->id()]);
          target = step(fail_[node->id()], letter, "fall");
        }
        fail_[child->id()] = target;
        if (target != root_) {
          child->note("→" + spelled_[target->id()]);
        }
        output_[child->id()] = ends_[target->id()] >= 0 ? target : output_[target->id()];
        queue.push_back(child);
      }
    }
    nodes_.drop("fall");
    nodes_.drop("cur");
  }

  // The node for the longest suffix of node's string plus `letter` that is in the trie.
  //
  // Follows the child for the letter if there is one; otherwise falls back along failure
  // links until there is one, or until the root. The pointer named `tag` shows the walk.
  TracedNode* step(TracedNode* node, const std::string& letter, const std::string& tag) {
    while (node != root_ && node->child(letter) == nullptr) {
      node = fail_[node->id()];
      nodes_.pointer(tag, node);
    }
    TracedNode* child = node->child(letter);
    if (child != nullptr) {
      node = child;
      nodes_.pointer(tag, node);
    }
    return node;
  }

  Tracer& t_;
  std::vector<std::string> patterns_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  // Four facts about every node, by node id.
  std::vector<std::string> spelled_;  // the letters from the root to the node
  std::vector<int> ends_;  // the pattern that ends at the node, or -1
  std::vector<TracedNode*> fail_;  // where to carry on when no child fits
  std::vector<TracedNode*> output_;  // the nearest node along the failure links where a pattern ends
};

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  std::vector<std::string> patterns;
  for (const Json& pattern : input["patterns"].as_array()) patterns.push_back(pattern.as_string());
  Automaton automaton(patterns, t);
  std::vector<std::pair<int, int>> found = automaton.find_all(text);
  if (found.empty()) t.note("None of the patterns occurs in the text");
}

ALGOVIZ_TOPIC("strings/aho-corasick", run)

}  // namespace
