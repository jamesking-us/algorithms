// A trie: a tree of letters in which the path from the root to a node spells a prefix.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string kAlphabet = "abcdefghijklmnopqrstuvwxyz";

// Stores words: non-empty strings of lowercase letters.
class Trie {
 public:
  explicit Trie(Tracer& t) : t_(t), nodes_(t.nodes("trie", "tree")) {
    root_ = nodes_.create(0, "·");
    ends_word_.push_back(false);
  }

  // Add a word. Returns false if it was already there.
  bool insert(const std::string& word) {
    t_.note("Insert \"" + word + "\"");
    TracedNode* cur = root_;
    nodes_.pointer("cur", cur);
    for (char ch : word) {
      std::string letter(1, ch);
      TracedNode* child = cur->child(letter);
      if (child == nullptr) {
        child = nodes_.create(0, letter);
        ends_word_.push_back(false);
        cur->set_child(letter, child);
      }
      cur = child;
      nodes_.pointer("cur", cur);
    }
    bool added = !ends_word_[cur->id()];
    if (added) {
      ends_word_[cur->id()] = true;
      cur->mark("done");
    } else {
      t_.note("\"" + word + "\" is already stored: nothing changes");
    }
    nodes_.drop("cur");
    return added;
  }

  // Is exactly this word stored?
  bool contains(const std::string& word) {
    t_.note("Search for the word \"" + word + "\"");
    TracedNode* end = walk(word);
    bool found = end != nullptr && ends_word_[end->id()];
    if (found) {
      t_.note("A word ends here: \"" + word + "\" is stored");
    } else if (end != nullptr) {
      t_.note("No word ends here: \"" + word + "\" is only the start of longer words");
    }
    nodes_.drop("cur");
    return found;
  }

  // Does any stored word begin with this prefix?
  bool starts_with(const std::string& prefix) {
    t_.note("Search for the prefix \"" + prefix + "\"");
    TracedNode* end = walk(prefix);
    if (end != nullptr) {
      t_.note("Every letter was matched: at least one word starts with \"" + prefix + "\"");
    }
    nodes_.drop("cur");
    return end != nullptr;
  }

  // Every stored word in alphabetical order, untraced.
  std::vector<std::string> words() const {
    std::vector<std::string> found;
    collect(root_, "", found);
    return found;
  }

 private:
  // Follow the letters of `text` down from the root. Returns the node reached, or nullptr.
  TracedNode* walk(const std::string& text) {
    TracedNode* cur = root_;
    nodes_.pointer("cur", cur);
    for (char ch : text) {
      std::string letter(1, ch);
      TracedNode* child = cur->child(letter);
      if (child == nullptr) {
        t_.note("No \"" + letter + "\" below this node: nothing stored starts with \"" + text + "\"");
        return nullptr;
      }
      cur = child;
      nodes_.pointer("cur", cur);
    }
    return cur;
  }

  void collect(const TracedNode* node, const std::string& prefix, std::vector<std::string>& found) const {
    if (ends_word_[node->id()]) {
      found.push_back(prefix);
    }
    for (char ch : kAlphabet) {
      std::string letter(1, ch);
      const TracedNode* child = node->child(letter);
      if (child != nullptr) {
        collect(child, prefix + letter, found);
      }
    }
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<bool> ends_word_;  // does a word end at this node? By node id.
};

void run(const Json& input, Tracer& t) {
  Trie trie(t);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    const std::string& word = operation[1].as_string();
    if (name == "insert") {
      trie.insert(word);
    } else if (name == "contains") {
      trie.contains(word);
    } else if (name == "starts_with") {
      trie.starts_with(word);
    }
  }
}

ALGOVIZ_TOPIC("trees/trie", run)

}  // namespace
