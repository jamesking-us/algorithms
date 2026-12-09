// Recursive descent: one function per rule of the grammar, each calling the others, build the parse tree of an expression.
#include <stdexcept>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The input does not follow the grammar.
struct ParseError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// Parses and evaluates expressions of single digits, +, -, * and parentheses.
//
//   expr   = term { ("+" | "-") term }
//   term   = factor { "*" factor }
//   factor = digit | "(" expr ")"
//
// Each rule is a method. A call of a method adds a node for its rule under the node of the
// rule that called it, so the tree grows as the calls go deeper.
class Parser {
 public:
  Parser(TracedText& text, Tracer& t) : text_(text), t_(t), tree_(t.nodes("parse tree", "tree")) {}

  // The value of the whole input. Throws ParseError if it is not an expression.
  int parse() {
    text_.pointer("pos", 0);
    int value = expr(nullptr);
    if (pos_ < text_.size()) {
      fail("an operator or the end");
    }
    return value;
  }

  // After an error, the rules still running fail too, innermost first.
  void abandon() {
    while (!pending_.empty()) {
      pending_.back()->mark("rejected");
      pending_.pop_back();
      t_.exit();
    }
  }

 private:
  // The next character, or 0 at the end of the input.
  char peek() { return pos_ < text_.size() ? text_.get(pos_) : '\0'; }

  // A new node, hung under `parent` after its other children.
  TracedNode* add(TracedNode* parent, const std::string& label) {
    TracedNode* node = tree_.create(0, label);
    if (parent != nullptr) {
      std::vector<TracedNode*> children = parent->children();
      children.push_back(node);
      parent->set_children(children);
    }
    return node;
  }

  TracedNode* open(const std::string& rule, TracedNode* parent) {
    t_.enter(rule, {{"pos", pos_}});
    TracedNode* node = add(parent, rule);
    node->mark("active");
    pending_.push_back(node);
    return node;
  }

  void close(TracedNode* node, int value) {
    node->note("=" + std::to_string(value));
    node->mark("done");
    pending_.pop_back();
    t_.exit();
  }

  // Consume the next character, which the caller has checked, as a leaf of the tree.
  char take(TracedNode* parent) {
    char symbol = text_.peek(pos_);
    TracedNode* leaf = add(parent, std::string(1, symbol));
    leaf->mark("done");
    text_.mark(pos_, "done");
    pos_++;
    text_.pointer("pos", pos_);
    return symbol;
  }

  [[noreturn]] void fail(const std::string& expected) {
    if (pos_ < text_.size()) {
      text_.mark(pos_, "rejected");
    }
    t_.note("Syntax error at position " + std::to_string(pos_) + ": expected " + expected);
    throw ParseError("expected " + expected + " at position " + std::to_string(pos_));
  }

  int expr(TracedNode* parent) {
    TracedNode* node = open("expr", parent);
    int value = term(node);
    for (char ahead = peek(); ahead == '+' || ahead == '-'; ahead = peek()) {
      char op = take(node);
      int right = term(node);
      value = op == '+' ? value + right : value - right;
    }
    close(node, value);
    return value;
  }

  int term(TracedNode* parent) {
    TracedNode* node = open("term", parent);
    int value = factor(node);
    while (peek() == '*') {
      take(node);
      value *= factor(node);
    }
    close(node, value);
    return value;
  }

  int factor(TracedNode* parent) {
    TracedNode* node = open("factor", parent);
    char ahead = peek();
    int value;
    if (ahead == '(') {
      take(node);
      value = expr(node);
      if (peek() != ')') {
        fail(")");
      }
      take(node);
    } else if (ahead >= '0' && ahead <= '9') {
      value = take(node) - '0';
    } else {
      fail("a digit or (");
    }
    close(node, value);
    return value;
  }

  TracedText& text_;
  Tracer& t_;
  TracedNodes tree_;
  int pos_ = 0;
  std::vector<TracedNode*> pending_;  // the nodes of the rules still running, innermost last
};

void run(const Json& input, Tracer& t) {
  t.legend("active", "Being parsed");
  t.legend("done", "Parsed");
  t.legend("rejected", "Failed");
  TracedText text = t.text("input", input["expression"].as_string());
  Parser parser(text, t);
  int value;
  try {
    value = parser.parse();
  } catch (const ParseError&) {
    parser.abandon();
    return;
  }
  t.set("value", value);
}

ALGOVIZ_TOPIC("strings/recursive-descent-parsing", run)

}  // namespace
