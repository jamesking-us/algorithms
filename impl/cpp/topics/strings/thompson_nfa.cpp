// Regular expressions by Thompson's construction: compile the expression to an NFA, then follow every path at once.
#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum class Kind { Char, Cat, Alt, Star, Plus, Opt };

// A node of the expression's syntax tree.
struct Tree {
  Kind kind;
  int at;  // where its character or operator stands in the expression; -1 for Cat
  std::unique_ptr<Tree> left;
  std::unique_ptr<Tree> right;
  int state = -1;  // the state made for it; Cat makes none
  int width = 0;  // the room its states take in the drawing: columns,
  int height = 0;  // and half rows

  Tree(Kind kind, int at, std::unique_ptr<Tree> l = nullptr, std::unique_ptr<Tree> r = nullptr)
      : kind(kind), at(at), left(std::move(l)), right(std::move(r)) {
    if (kind == Kind::Char) {
      width = 1;
      height = 2;
    } else if (kind == Kind::Cat) {  // side by side
      width = left->width + right->width;
      height = std::max(left->height, right->height);
    } else if (kind == Kind::Alt) {  // the split state, then one side above the other
      width = 1 + std::max(left->width, right->width);
      height = left->height + right->height;
    } else {  // a repetition: the split state under the body
      width = left->width;
      height = left->height + 2;
    }
  }
};

// Reads an expression made of characters, `|`, `*`, `+`, `?` and parentheses.
//
// alternation = sequence { "|" sequence };  sequence = repeat { repeat };
// repeat = atom { "*" | "+" | "?" };  atom = character | "(" alternation ")".
// The expression is taken to be well formed.
class Parser {
 public:
  explicit Parser(const std::string& source) : source_(source) {}

  std::unique_ptr<Tree> alternation() {
    std::unique_ptr<Tree> tree = sequence();
    while (peek() == '|') {
      int at = pos_;
      pos_++;
      std::unique_ptr<Tree> right = sequence();
      tree = std::make_unique<Tree>(Kind::Alt, at, std::move(tree), std::move(right));
    }
    return tree;
  }

 private:
  // The next character, or 0 at the end.
  char peek() const { return pos_ < static_cast<int>(source_.size()) ? source_[pos_] : '\0'; }

  std::unique_ptr<Tree> sequence() {
    std::unique_ptr<Tree> tree = repeat();
    while (peek() != '\0' && peek() != '|' && peek() != ')') {
      std::unique_ptr<Tree> right = repeat();
      tree = std::make_unique<Tree>(Kind::Cat, -1, std::move(tree), std::move(right));
    }
    return tree;
  }

  std::unique_ptr<Tree> repeat() {
    std::unique_ptr<Tree> tree = atom();
    while (peek() == '*' || peek() == '+' || peek() == '?') {
      Kind kind = peek() == '*' ? Kind::Star : peek() == '+' ? Kind::Plus : Kind::Opt;
      tree = std::make_unique<Tree>(kind, pos_, std::move(tree));
      pos_++;
    }
    return tree;
  }

  std::unique_ptr<Tree> atom() {
    if (peek() == '(') {
      pos_++;
      std::unique_ptr<Tree> tree = alternation();
      pos_++;  // the closing parenthesis
      return tree;
    }
    std::unique_ptr<Tree> tree = std::make_unique<Tree>(Kind::Char, pos_);
    pos_++;
    return tree;
  }

  std::string source_;
  int pos_ = 0;
};

// A loose arrow: (state, 0) is the state's arrow `out`; (state, 1) is `out1`.
using Exit = std::pair<int, int>;

// A piece of the machine under construction: where it starts, and its arrows that lead nowhere yet.
struct Fragment {
  int start;
  std::vector<Exit> exits;
};

// The machine. States are numbered from 0 in the order they are made.
//
// A character state reads its character and moves on along `out`. A split state reads
// nothing and moves on along both `out` and `out1`. The accepting state has no arrow.
class Nfa {
 public:
  Nfa(TracedText& regex, Tracer& t) : regex_(regex) {
    std::string source = regex.str();
    std::unique_ptr<Tree> tree = Parser(source).alternation();
    Fragment whole = build(*tree, source);
    accept_ = add_state("ok", '\0', -1);
    patch(whole.exits, accept_);
    start_ = whole.start;

    place(*tree, 0, 0);
    column_[accept_] = tree->width;
    row_[accept_] = tree->height / 2;
    graph_ = std::make_unique<TracedGraph>(t.graph("nfa", drawing(tree->width, tree->height)));
    t.note("A letter state reads its letter and moves on; an operator state moves on without reading");
    seen_.assign(label_.size(), -1);
  }

  // Does the expression match the whole text? Keeps the set of states the machine could be in.
  bool matches(TracedText& text, Tracer& t) {
    std::vector<int> current;
    reach(start_, 0, current);
    for (int state : current) {
      graph_->mark_node(state, "active");
    }
    t.set("active", static_cast<int>(current.size()));
    for (int i = 0; i < text.size(); i++) {
      text.pointer("i", i);
      char letter = text.get(i);
      std::vector<int> reached;
      for (int state : current) {
        if (reads_[state] == letter) {
          graph_->inspect(state, out_[state]);
          reach(out_[state], i + 1, reached);
        }
      }
      for (int state : current) {
        if (seen_[state] != i + 1) {
          graph_->mark_node(state, "idle");
        }
      }
      for (int state : reached) {
        graph_->mark_node(state, "active");
      }
      current = reached;
      t.set("active", static_cast<int>(current.size()));
      if (current.empty()) {
        t.note("No state is left: no text that begins like this can match");
        return false;
      }
    }
    if (std::find(current.begin(), current.end(), accept_) != current.end()) {
      graph_->mark_node(accept_, "done");
      t.note("The text has been read and ok is among the states: it matches");
      return true;
    }
    t.note("The text has been read and ok is not among the states: no match");
    return false;
  }

 private:
  // `reads` is the character the state reads, or 0 if it reads nothing.
  int add_state(const std::string& label, char reads, int at) {
    label_.push_back(label);
    reads_.push_back(reads);
    out_.push_back(-1);
    out1_.push_back(-1);
    column_.push_back(0);
    row_.push_back(0);
    if (at >= 0) {
      regex_.mark(at, "done");
    }
    return static_cast<int>(label_.size()) - 1;
  }

  // Point every loose arrow at the target.
  void patch(const std::vector<Exit>& exits, int target) {
    for (const auto& [state, which] : exits) {
      if (which == 0) {
        out_[state] = target;
      } else {
        out1_[state] = target;
      }
    }
  }

  // Thompson's construction: one case for each kind of node, working upwards from the characters.
  Fragment build(Tree& tree, const std::string& source) {
    if (tree.kind == Kind::Char) {
      int state = add_state(std::string(1, source[tree.at]), source[tree.at], tree.at);
      tree.state = state;
      return {state, {{state, 0}}};
    }
    Fragment left = build(*tree.left, source);
    if (tree.kind == Kind::Cat) {  // left, then right
      Fragment right = build(*tree.right, source);
      patch(left.exits, right.start);
      return {left.start, right.exits};
    }
    if (tree.kind == Kind::Alt) {  // a split state chooses left or right
      Fragment right = build(*tree.right, source);
      int state = add_state("|", '\0', tree.at);
      tree.state = state;
      out_[state] = left.start;
      out1_[state] = right.start;
      std::vector<Exit> exits = left.exits;
      exits.insert(exits.end(), right.exits.begin(), right.exits.end());
      return {state, exits};
    }
    // The three repetitions: a split state either enters the body or leaves.
    int state = add_state(std::string(1, source[tree.at]), '\0', tree.at);
    tree.state = state;
    out_[state] = left.start;
    if (tree.kind == Kind::Opt) {  // the body once, or not at all
      std::vector<Exit> exits = left.exits;
      exits.emplace_back(state, 1);
      return {state, exits};
    }
    patch(left.exits, state);  // after the body, back to the choice
    if (tree.kind == Kind::Star) {  // the choice comes first: the body may be skipped
      return {state, {{state, 1}}};
    }
    return {left.start, {{state, 1}}};  // plus: the body comes first
  }

  // Lay the states out left to right in the order the text meets them, in a box whose corner is given.
  //
  // The two sides of an alternation go above one another, and the split state of a
  // repetition goes under the body it repeats.
  void place(const Tree& tree, int column, int row) {
    if (tree.kind == Kind::Char) {
      column_[tree.state] = column;
      row_[tree.state] = row + 1;
    } else if (tree.kind == Kind::Cat) {
      place(*tree.left, column, row + (tree.height - tree.left->height) / 2);
      place(*tree.right, column + tree.left->width, row + (tree.height - tree.right->height) / 2);
    } else if (tree.kind == Kind::Alt) {
      column_[tree.state] = column;
      row_[tree.state] = row + tree.height / 2;
      place(*tree.left, column + 1, row);
      place(*tree.right, column + 1, row + tree.left->height);
    } else {
      place(*tree.left, column, row);
      column_[tree.state] = tree.kind == Kind::Plus ? column + tree.width - 1 : column;
      row_[tree.state] = row + tree.left->height + 1;
    }
  }

  // The machine in the standard graph shape. A node's label is what the state reads, or its operator.
  Json drawing(int columns, int rows) const {
    Json::Array nodes;
    Json::Array edges;
    for (int s = 0; s < static_cast<int>(label_.size()); s++) {
      double x = 0.04 + 0.92 * column_[s] / columns;
      double y = 0.5 + 0.4 * (2 * row_[s] - rows) / std::max(1, rows - 2);
      nodes.push_back(Json(Json::Object{{"label", label_[s]}, {"x", x}, {"y", y}}));
      if (out_[s] >= 0) edges.push_back(Json(Json::Array{s, out_[s]}));
      if (out1_[s] >= 0) edges.push_back(Json(Json::Array{s, out1_[s]}));
    }
    return Json(Json::Object{{"directed", true}, {"nodes", Json(nodes)}, {"edges", Json(edges)}});
  }

  // Add a state to the set being gathered. A split state is passed through at once, along both arrows.
  void reach(int state, int step, std::vector<int>& reached) {
    if (seen_[state] == step) return;
    seen_[state] = step;
    if (out1_[state] >= 0) {  // only split states have a second arrow
      graph_->inspect(state, out_[state]);
      reach(out_[state], step, reached);
      graph_->inspect(state, out1_[state]);
      reach(out1_[state], step, reached);
      return;
    }
    reached.push_back(state);
    graph_->mark_node(state, "frontier");
  }

  TracedText& regex_;
  std::unique_ptr<TracedGraph> graph_;
  std::vector<std::string> label_;  // what a state shows: its character, its operator, or "ok"
  std::vector<char> reads_;
  std::vector<int> out_;
  std::vector<int> out1_;
  std::vector<int> column_;  // where the state is drawn
  std::vector<int> row_;
  std::vector<int> seen_;  // the last step at which each state was reached
  int start_ = -1;
  int accept_ = -1;
};

void run(const Json& input, Tracer& t) {
  TracedText regex = t.text("regex", input["regex"].as_string());
  TracedText text = t.text("text", input["text"].as_string());
  text.align(regex, 0);  // one picture: the text under the expression
  Nfa nfa(regex, t);
  nfa.matches(text, t);
}

ALGOVIZ_TOPIC("strings/thompson-nfa", run)

}  // namespace
