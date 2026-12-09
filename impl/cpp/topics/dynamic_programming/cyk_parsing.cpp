// CYK parsing: decide whether a grammar in Chomsky normal form derives a sentence, shortest pieces first.
#include <algorithm>
#include <iterator>
#include <utility>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

struct Binary {
  int head, left, right;  // head -> left right
};

struct Unary {
  int head;  // head -> terminal
  char terminal;
};

// One row per nonterminal and one column per piece of the sentence, shortest pieces first.
// A 1 in row A, column "aab" means that A derives "aab".
std::vector<std::string> pieces(const std::string& sentence) {
  const int n = static_cast<int>(sentence.size());
  std::vector<std::string> out;
  for (int length = 1; length <= n; length++) {
    for (int start = 0; start + length <= n; start++) {
      out.push_back(sentence.substr(start, length));
    }
  }
  return out;
}

// A grammar in Chomsky normal form. Every rule is either A -> B C (`binary`, as indices into
// `nonterminals`) or A -> a (`unary`: a nonterminal index and one character). The first
// nonterminal is the start symbol.
class Parser {
 public:
  Parser(Tracer& t, const std::vector<std::string>& nonterminals, std::vector<Binary> binary, std::vector<Unary> unary,
         const std::string& sentence)
      : t_(t),
        nonterminals_(nonterminals),
        binary_(std::move(binary)),
        unary_(std::move(unary)),
        n_(static_cast<int>(sentence.size())),
        derives_(t.table("derives", nonterminals, pieces(sentence))),
        words_(t.text("sentence", sentence)) {}

  // The column of the piece that starts at `start` and is `length` characters long.
  int column(int start, int length) const {
    int before = 0;
    for (int shorter = 1; shorter < length; shorter++) {
      before += n_ - shorter + 1;  // the number of pieces that are `shorter` long
    }
    return before + start;
  }

  // Fill the table and report whether the start symbol derives the whole sentence.
  bool parse() {
    for (int start = 0; start < n_; start++) {
      const char ch = words_.get(start);
      for (const Unary& rule : unary_) {
        if (rule.terminal == ch) {
          derives_.set(rule.head, column(start, 1), 1);
        }
      }
    }

    for (int length = 2; length <= n_; length++) {
      for (int start = 0; start + length <= n_; start++) {
        const int piece = column(start, length);
        for (int split = 1; split < length; split++) {  // the first `split` characters, then the rest
          words_.range("left", start, start + split - 1);
          words_.range("right", start + split, start + length - 1);
          const int first = column(start, split);
          const int rest = column(start + split, length - split);
          for (const Binary& rule : binary_) {
            if (derives_.value(rule.head, piece) == 0 && derives_.get(rule.left, first) == 1 &&
                derives_.get(rule.right, rest) == 1) {
              derives_.set(rule.head, piece, 1);  // head -> left right fits this split
            }
          }
        }
      }
    }
    words_.range("left", 1, 0);
    words_.range("right", 1, 0);

    const int whole = column(0, n_);
    if (derives_.value(0, whole) == 0) {
      derives_.mark(0, whole, "rejected");
      t_.set("accepted", "no");
      return false;
    }
    t_.set("accepted", "yes");
    TracedNodes tree = t_.nodes("parse tree", "tree");
    grow(tree, tree.create(0, nonterminals_[0]), 0, 0, n_);
    return true;
  }

 private:
  // Hang below `node` one way in which nonterminal `head` derives the piece, and mark the cells it uses.
  void grow(TracedNodes& tree, TracedNode* node, int head, int start, int length) {
    derives_.mark(head, column(start, length), "path");
    if (length == 1) {
      node->set_children({tree.create(0, std::string(1, words_.peek(start)))});
      return;
    }
    for (int split = 1; split < length; split++) {
      const int first = column(start, split);
      const int rest = column(start + split, length - split);
      for (const Binary& rule : binary_) {
        if (rule.head == head && derives_.value(rule.left, first) == 1 && derives_.value(rule.right, rest) == 1) {
          TracedNode* left_node = tree.create(0, nonterminals_[rule.left]);
          TracedNode* right_node = tree.create(0, nonterminals_[rule.right]);
          node->set_children({left_node, right_node});
          grow(tree, left_node, rule.left, start, split);
          grow(tree, right_node, rule.right, start + split, length - split);
          return;
        }
      }
    }
  }

  Tracer& t_;
  const std::vector<std::string>& nonterminals_;
  std::vector<Binary> binary_;
  std::vector<Unary> unary_;
  int n_;
  TracedGrid derives_;
  TracedText words_;
};

// The grammar in one line, such as "S -> A B | B C; A -> a".
std::string describe(const std::vector<std::string>& nonterminals, const std::vector<Binary>& binary,
                     const std::vector<Unary>& unary) {
  std::string out;
  for (int k = 0; k < static_cast<int>(nonterminals.size()); k++) {
    std::vector<std::string> options;
    for (const Binary& rule : binary) {
      if (rule.head == k) options.push_back(nonterminals[rule.left] + " " + nonterminals[rule.right]);
    }
    for (const Unary& rule : unary) {
      if (rule.head == k) options.emplace_back(1, rule.terminal);
    }
    if (options.empty()) continue;
    if (!out.empty()) out += "; ";
    out += nonterminals[k] + " ->";
    for (std::size_t i = 0; i < options.size(); i++) {
      out += (i == 0 ? " " : " | ") + options[i];
    }
  }
  return out;
}

int index_of(const std::vector<std::string>& names, const std::string& name) {
  return static_cast<int>(std::distance(names.begin(), std::find(names.begin(), names.end(), name)));
}

// Does the grammar derive the sentence? Rules come as names: ["S", "A", "B"] is S -> A B and
// ["A", "a"] is A -> a. The sentence has at least one character.
bool cyk(const std::vector<std::string>& nonterminals, const Json& binary, const Json& unary,
         const std::string& sentence, Tracer& t) {
  std::vector<Binary> binary_rules;
  for (const Json& rule : binary.as_array()) {
    binary_rules.push_back({index_of(nonterminals, rule[0].as_string()), index_of(nonterminals, rule[1].as_string()),
                            index_of(nonterminals, rule[2].as_string())});
  }
  std::vector<Unary> unary_rules;
  for (const Json& rule : unary.as_array()) {
    unary_rules.push_back({index_of(nonterminals, rule[0].as_string()), rule[1].as_string()[0]});
  }
  t.note("Grammar: " + describe(nonterminals, binary_rules, unary_rules));
  return Parser(t, nonterminals, binary_rules, unary_rules, sentence).parse();
}

void run(const Json& input, Tracer& t) {
  std::vector<std::string> nonterminals;
  for (const Json& name : input["nonterminals"].as_array()) {
    nonterminals.push_back(name.as_string());
  }
  cyk(nonterminals, input["binary"], input["unary"], input["sentence"].as_string(), t);
}

ALGOVIZ_TOPIC("dynamic-programming/cyk-parsing", run)

}  // namespace
