// A ternary search tree: a trie whose nodes hold one letter and three links, to smaller letters, to the next letter, and to larger letters.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char* const kLess = "<";   // to letters that come before this one, in the same position of a word
const char* const kMatch = "=";  // to the next letter of the words that have this letter here
const char* const kMore = ">";   // to letters that come after this one, in the same position

// Stores words: non-empty strings of lowercase letters.
//
// Each node holds one letter (its value is the letter's character code). Along the
// `<` and `>` links the letters of one position form a binary search tree; following
// `=` moves on to the next position. A word is stored if its walk ends at a marked node.
class TernarySearchTree {
 public:
  explicit TernarySearchTree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) {}

  // Add a word, creating the nodes its walk is missing. Returns false if it was already there.
  bool insert(const std::string& word) {
    clear_marks();
    t_.note("Insert \"" + word + "\"");
    if (root_ == nullptr) {
      root_ = create(word[0]);
      nodes_.pointer("root", root_);
    }
    TracedNode* cur = root_;
    std::size_t i = 0;
    t_.set("letter", std::string(1, word[i]));
    while (true) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      int letter = word[i];
      const char* side = nullptr;
      if (letter < here) {
        side = kLess;
      } else if (letter > here) {
        side = kMore;
      } else if (i == word.size() - 1) {
        break;  // the last letter matches: the word ends at this node
      } else {
        side = kMatch;
        ++i;
        t_.set("letter", std::string(1, word[i]));
      }
      TracedNode* child = cur->child(side);
      if (child == nullptr) {
        child = create(word[i]);
        cur->set_child(side, child);
      }
      cur = child;
    }
    bool added = !ends_word_[static_cast<std::size_t>(cur->id())];
    if (added) {
      ends_word_[static_cast<std::size_t>(cur->id())] = true;
      cur->mark("done");
    } else {
      t_.note("\"" + word + "\" is already stored: nothing changes");
    }
    nodes_.drop("cur");
    return added;
  }

  // Is exactly this word stored?
  bool contains(const std::string& word) {
    clear_marks();
    t_.note("Search for \"" + word + "\"");
    TracedNode* end = walk(word);
    bool found = end != nullptr && ends_word_[static_cast<std::size_t>(end->id())];
    if (found) {
      t_.note("A word ends here: \"" + word + "\" is stored");
    } else if (end != nullptr) {
      t_.note("No word ends here: \"" + word + "\" is only the start of longer words");
    }
    if (root_ != nullptr) {
      nodes_.drop("cur");
    }
    return found;
  }

  // Every stored word that starts with `prefix`, in alphabetical order.
  std::vector<std::string> with_prefix(const std::string& prefix) {
    clear_marks();
    t_.note("Find the words that start with \"" + prefix + "\"");
    std::vector<std::string> found;
    TracedNode* end = walk(prefix);
    if (end != nullptr) {
      t_.note("Every word that starts with \"" + prefix + "\" ends at this node or below its \"=\" link");
      if (ends_word_[static_cast<std::size_t>(end->id())]) {
        add_found(end, prefix, found);
      }
      collect(end->child(kMatch), prefix, found);
    }
    std::string list;
    for (const std::string& word : found) {
      list += (list.empty() ? "" : ", ") + word;
    }
    t_.set("found", found.empty() ? "none" : list);
    if (root_ != nullptr) {
      nodes_.drop("cur");
    }
    return found;
  }

 private:
  // Follow the letters of `text` down from the root. Returns the node of its last letter, or nullptr.
  TracedNode* walk(const std::string& text) {
    TracedNode* cur = root_;
    std::size_t i = 0;
    t_.set("letter", std::string(1, text[i]));
    while (cur != nullptr) {
      nodes_.pointer("cur", cur);
      int here = cur->value();
      int letter = text[i];
      const char* side = nullptr;
      if (letter < here) {
        side = kLess;
      } else if (letter > here) {
        side = kMore;
      } else if (i == text.size() - 1) {
        return cur;
      } else {
        side = kMatch;
        ++i;
        t_.set("letter", std::string(1, text[i]));
      }
      TracedNode* child = cur->child(side);
      if (child == nullptr) {
        t_.note(std::string("No \"") + side + "\" link here: nothing stored starts with \"" + text.substr(0, i + 1) + "\"");
      }
      cur = child;
    }
    return nullptr;
  }

  // Add every word in this subtree to `found`, in alphabetical order: `<` side, this node, `=` side, `>` side.
  void collect(TracedNode* node, const std::string& prefix, std::vector<std::string>& found) {
    if (node == nullptr) {
      return;
    }
    collect(node->child(kLess), prefix, found);
    nodes_.pointer("cur", node);
    std::string word = prefix + static_cast<char>(node->peek());
    if (ends_word_[static_cast<std::size_t>(node->id())]) {
      add_found(node, word, found);
    }
    collect(node->child(kMatch), word, found);
    collect(node->child(kMore), prefix, found);
  }

  void add_found(TracedNode* node, const std::string& word, std::vector<std::string>& found) {
    found.push_back(word);
    node->mark("path");
    marked_.push_back(node);
  }

  TracedNode* create(char letter) {
    ends_word_.push_back(false);
    return nodes_.create(letter, std::string(1, letter));
  }

  // Found words go back to being plain word ends.
  void clear_marks() {
    for (TracedNode* node : marked_) {
      node->mark("done");
    }
    marked_.clear();
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<bool> ends_word_;  // does a word end at this node? By node id.
  std::vector<TracedNode*> marked_;  // word ends the last prefix search marked as found
};

void run(const Json& input, Tracer& t) {
  TernarySearchTree tree(t);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    const std::string& word = operation[1].as_string();
    if (name == "insert") {
      tree.insert(word);
    } else if (name == "contains") {
      tree.contains(word);
    } else if (name == "with_prefix") {
      tree.with_prefix(word);
    }
  }
}

ALGOVIZ_TOPIC("trees/ternary-search-tree", run)

}  // namespace
