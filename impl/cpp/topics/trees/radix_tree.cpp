// A radix tree: a trie in which every chain of single children is squeezed into one link that carries a string.
#include <cstddef>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const std::string kAlphabet = "abcdefghijklmnopqrstuvwxyz";

// How many leading letters two strings share.
std::size_t common_prefix(const std::string& a, const std::string& b) {
  std::size_t count = 0;
  while (count < a.size() && count < b.size() && a[count] == b[count]) {
    ++count;
  }
  return count;
}

// Stores words: non-empty strings of lowercase letters.
//
// Every link carries one or more letters, and the links out of one node all begin with
// different letters. Apart from the root, a node exists only where a word ends or where
// two or more words part: no node is there just to pass one letter on.
class RadixTree {
 public:
  explicit RadixTree(Tracer& t) : t_(t), nodes_(t.nodes("tree", "tree")) { root_ = create(); }

  // Add a word. Returns false if it was already there.
  bool insert(const std::string& word) {
    clear_marks();
    t_.note("Insert \"" + word + "\"");
    TracedNode* cur = root_;
    nodes_.pointer("cur", cur);
    std::size_t done = 0;
    while (done < word.size()) {
      progress(word, done);
      std::string rest = word.substr(done);
      std::string label = label_for(cur, rest[0]);
      if (label.empty()) {
        // Nothing below starts with the next letter: the whole rest becomes one new link.
        TracedNode* leaf = create();
        link(cur, rest, leaf);
        cur = leaf;
        done = word.size();
      } else {
        std::size_t shared = common_prefix(label, rest);
        TracedNode* child = cur->child(label);
        if (shared < label.size()) {
          child = split(cur, label, shared, rest);
        }
        cur = child;
        done += shared;
      }
      nodes_.pointer("cur", cur);
    }
    progress(word, done);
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
    clear_marks();
    t_.note("Search for the word \"" + word + "\"");
    TracedNode* end = walk(word);
    bool found = false;
    if (end != nullptr) {
      if (!inside_.empty()) {
        t_.note("\"" + word + "\" ends inside the link \"" + inside_ + "\", where there is no node: it is not stored");
      } else if (ends_word_[end->id()]) {
        found = true;
        t_.note("A word ends here: \"" + word + "\" is stored");
      } else {
        t_.note("No word ends here: \"" + word + "\" is only the start of longer words");
      }
    }
    nodes_.drop("cur");
    return found;
  }

  // Every stored word that begins with this prefix, in alphabetical order.
  std::vector<std::string> starts_with(const std::string& prefix) {
    clear_marks();
    t_.note("Find the words that start with \"" + prefix + "\"");
    t_.set("found", "nothing");
    std::vector<std::string> found;
    TracedNode* top = walk(prefix);
    if (top != nullptr) {
      if (!inside_.empty()) {
        nodes_.pointer("cur", top);
        t_.note("\"" + prefix + "\" ended inside the link \"" + inside_ +
                "\" above this node: every word at or below it starts with \"" + prefix + "\"");
      } else {
        t_.note("Every word at or below this node starts with \"" + prefix + "\"");
      }
      collect(top, prefix + beyond_, found);
    }
    nodes_.drop("cur");
    return found;
  }

  // Every stored word in alphabetical order, untraced.
  std::vector<std::string> words() const {
    std::vector<std::string> found;
    gather(root_, "", found);
    return found;
  }

 private:
  // Put a node on the link `label` below `above`, after its first `shared` letters. Returns the new node.
  TracedNode* split(TracedNode* above, const std::string& label, std::size_t shared, const std::string& rest) {
    std::string head = label.substr(0, shared);
    std::string tail = label.substr(shared);
    if (shared == rest.size()) {
      t_.note("\"" + rest + "\" ends inside the link \"" + label + "\": split it into \"" + head + "\" and \"" + tail +
              "\" to make a node where the word ends");
    } else {
      t_.note("The link \"" + label + "\" and \"" + rest + "\" part after \"" + head + "\": split it into \"" + head +
              "\" and \"" + tail + "\"");
    }
    TracedNode* below = above->child(label);
    TracedNode* middle = create();
    link(middle, tail, below);
    above->set_child(label, nullptr);
    link(above, head, middle);
    return middle;
  }

  // Follow `text` down from the root.
  //
  // Returns the node where it ends. If it ends inside a link, returns the node below that
  // link, and leaves the link's label in `inside_` and its unused letters in `beyond_`.
  // Returns nullptr if the tree parts from the text.
  TracedNode* walk(const std::string& text) {
    inside_.clear();
    beyond_.clear();
    TracedNode* cur = root_;
    nodes_.pointer("cur", cur);
    std::size_t done = 0;
    while (done < text.size()) {
      progress(text, done);
      std::string rest = text.substr(done);
      std::string label = label_for(cur, rest[0]);
      if (label.empty()) {
        t_.note("No link below this node starts with \"" + rest.substr(0, 1) + "\": nothing stored starts with \"" +
                text + "\"");
        return nullptr;
      }
      std::size_t shared = common_prefix(label, rest);
      if (shared < label.size() && shared < rest.size()) {
        t_.note("The link \"" + label + "\" and \"" + rest + "\" part after \"" + label.substr(0, shared) +
                "\": nothing stored starts with \"" + text + "\"");
        return nullptr;
      }
      cur = cur->child(label);
      if (shared < label.size()) {
        inside_ = label;
        beyond_ = label.substr(shared);
        done = text.size();
      } else {
        done += shared;
        nodes_.pointer("cur", cur);
      }
    }
    progress(text, done);
    return cur;
  }

  // Visit the subtree under `node`, whose path spells `text`, and add its words to `found` in order.
  void collect(TracedNode* node, const std::string& text, std::vector<std::string>& found) {
    if (ends_word_[node->id()]) {
      found.push_back(text);
      node->mark("path");
      marked_.push_back(node);
      std::string joined;
      for (std::size_t i = 0; i < found.size(); ++i) {
        joined += (i > 0 ? ", " : "") + found[i];
      }
      t_.set("found", joined);
    }
    for (char letter : kAlphabet) {
      std::string label = label_for(node, letter);
      if (!label.empty()) {
        TracedNode* below = node->child(label);
        nodes_.pointer("cur", below);
        collect(below, text + label, found);
      }
    }
  }

  // A new node with no links.
  TracedNode* create() {
    ends_word_.push_back(false);
    labels_.emplace_back(kAlphabet.size());
    return nodes_.create(0, "·");
  }

  // The label of the link below `node` that starts with `letter`, or "" if there is none.
  const std::string& label_for(const TracedNode* node, char letter) const {
    return labels_[node->id()][static_cast<std::size_t>(letter - 'a')];
  }

  // Hang `below` under `above` on a link that carries `label`, in place of any link with the same first letter.
  void link(TracedNode* above, const std::string& label, TracedNode* below) {
    labels_[above->id()][static_cast<std::size_t>(label[0] - 'a')] = label;
    above->set_child(label, below);
  }

  // Show how much of the text has been matched: a bar stands between the matched letters and the rest.
  void progress(const std::string& text, std::size_t done) {
    t_.set("matched", text.substr(0, done) + "|" + text.substr(done));
  }

  // Turn the word ends that the last prefix query marked back into plain word ends.
  void clear_marks() {
    for (TracedNode* node : marked_) {
      node->mark("done");
    }
    marked_.clear();
  }

  void gather(const TracedNode* node, const std::string& text, std::vector<std::string>& found) const {
    if (ends_word_[node->id()]) {
      found.push_back(text);
    }
    for (char letter : kAlphabet) {
      const std::string& label = label_for(node, letter);
      if (!label.empty()) {
        gather(node->child(label), text + label, found);
      }
    }
  }

  Tracer& t_;
  TracedNodes nodes_;
  TracedNode* root_ = nullptr;
  std::vector<bool> ends_word_;  // does a word end at this node? By node id.
  std::vector<std::vector<std::string>> labels_;  // by node id: the label of the link that starts with each letter, or ""
  std::vector<TracedNode*> marked_;  // word ends still marked by the last prefix query
  std::string inside_;  // set by walk: the label of the link that the text ended inside, or ""
  std::string beyond_;  // set by walk: the letters of that link that lie beyond the end of the text
};

void run(const Json& input, Tracer& t) {
  RadixTree tree(t);
  for (const Json& operation : input["operations"].as_array()) {
    const std::string& name = operation[0].as_string();
    const std::string& word = operation[1].as_string();
    if (name == "insert") {
      tree.insert(word);
    } else if (name == "contains") {
      tree.contains(word);
    } else if (name == "starts_with") {
      tree.starts_with(word);
    }
  }
}

ALGOVIZ_TOPIC("trees/radix-tree", run)

}  // namespace
