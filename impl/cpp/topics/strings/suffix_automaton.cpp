// Suffix automaton: the smallest automaton that accepts every substring of a text, built one character at a time.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int kLen = 0;  // the columns of the table of states
const int kLink = 1;

// States joined by transitions, each labelled with a character.
//
// A state stands for a set of substrings that end at the same places in the text. `len` is
// the length of the longest of them, and the suffix `link` leads to the state of the longest
// suffix that ends at more places. Reading a substring from state 0 along the transitions
// always ends in a state; reading anything else falls off.
class SuffixAutomaton {
 public:
  SuffixAutomaton(const TracedText& text, Tracer& t)
      : t_(t), table_(t.table("states", row_labels(text.size()), {"len", "link"})), graph_(t.nodes("automaton", "tree")) {
    std::set<char> letters(text.str().begin(), text.str().end());
    alphabet_.assign(letters.begin(), letters.end());
    last_ = new_state(0);  // state 0 stands for the empty string
    table_.set(0, kLink, -1);
  }

  // Add one character to the end of the text read so far.
  void extend(char ch) {
    std::string letter(1, ch);
    int last_len = table_.get(last_, kLen);
    int cur = new_state(last_len + 1);
    graph_.pointer("cur", nodes_[cur]);
    // Every suffix of the old text that cannot yet be followed by the letter gets a transition to cur.
    int p = last_;
    graph_.pointer("p", nodes_[p]);
    while (p >= 0 && nodes_[p]->child(letter) == nullptr) {
      nodes_[p]->set_child(letter, nodes_[cur]);
      p = follow(p, "p");
    }
    if (p < 0) {
      table_.set(cur, kLink, 0);  // no shorter suffix occurred before: link to the empty string
    } else {
      int q = nodes_[p]->child(letter)->id();
      graph_.pointer("q", nodes_[q]);
      int p_len = table_.get(p, kLen);
      int q_len = table_.get(q, kLen);
      if (p_len + 1 == q_len) {
        table_.set(cur, kLink, q);  // q's longest string is exactly the suffix: link to it
      } else {
        // q also holds longer strings that do not end here: split off a clone for the shorter ones.
        int clone = new_state(p_len + 1);
        graph_.pointer("clone", nodes_[clone]);
        int q_link = table_.get(q, kLink);
        table_.set(clone, kLink, q_link);
        for (char c : alphabet_) {
          TracedNode* target = nodes_[q]->child(std::string(1, c));
          if (target != nullptr) {
            nodes_[clone]->set_child(std::string(1, c), target);
          }
        }
        while (p >= 0 && nodes_[p]->child(letter) == nodes_[q]) {
          nodes_[p]->set_child(letter, nodes_[clone]);
          p = follow(p, "p");
        }
        table_.set(q, kLink, clone);
        table_.set(cur, kLink, clone);
        graph_.drop("clone");
      }
      graph_.drop("q");
    }
    graph_.drop("p");
    last_ = cur;
    graph_.pointer("last", nodes_[cur]);
  }

  // The states of the text's suffixes: last, and everything along its suffix links.
  void mark_suffixes() {
    int p = last_;
    while (p > 0) {
      nodes_[p]->mark("done");
      p = table_.get(p, kLink);
    }
  }

  // Each state s stands for len[s] - len[link[s]] different substrings, and no two states share one.
  int count_distinct() {
    int total = 0;
    for (int s = 1; s < static_cast<int>(nodes_.size()); s++) {
      int longest = table_.get(s, kLen);
      int link = table_.get(s, kLink);
      int shortest = table_.get(link, kLen) + 1;
      total += longest - shortest + 1;
      t_.set("distinct substrings", total);
    }
    return total;
  }

  TracedNodes& graph() { return graph_; }

 private:
  // One row for each of the most states a text of n characters can need.
  static std::vector<std::string> row_labels(int n) {
    std::vector<std::string> labels;
    for (int s = 0; s < std::max(n + 1, 2 * n - 1); s++) labels.push_back(std::to_string(s));
    return labels;
  }

  int new_state(int length) {
    TracedNode* node = graph_.create(static_cast<int>(nodes_.size()));
    nodes_.push_back(node);
    table_.set(node->id(), kLen, length);
    return node->id();
  }

  // The suffix link of state p, shown by moving the pointer `name` there (-1 from state 0).
  int follow(int p, const std::string& name) {
    p = table_.get(p, kLink);
    if (p >= 0) {
      graph_.pointer(name, nodes_[p]);
    }
    return p;
  }

  Tracer& t_;
  TracedGrid table_;
  TracedNodes graph_;
  std::vector<char> alphabet_;
  std::vector<TracedNode*> nodes_;  // node s is state s
  int last_ = 0;
};

void run(const Json& input, Tracer& t) {
  TracedText text = t.text("text", input["text"].as_string());
  SuffixAutomaton automaton(text, t);
  for (int i = 0; i < text.size(); i++) {
    text.pointer("i", i);
    automaton.extend(text.get(i));
    text.range("read", 0, i);
  }
  text.pointer("i", -1);
  automaton.graph().drop("cur");
  t.note("Mark the final states: from last along the suffix links, the states that reading a suffix of the text ends in");
  automaton.mark_suffixes();
  automaton.count_distinct();
}

ALGOVIZ_TOPIC("strings/suffix-automaton", run)

}  // namespace
