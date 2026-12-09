// Shunting-yard: turn an infix expression into postfix with a stack of operators, then evaluate the postfix with a stack of values.
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// How tightly each operator binds. "(" binds least of all, so nothing is ever popped past it.
int precedence(char symbol) {
  switch (symbol) {
    case '(': return 0;
    case '+': case '-': return 1;
    case '*': return 2;
    default: return 3;  // '^'
  }
}

const char kRightAssociative = '^';  // 2^3^2 is 2^(3^2); the others group to the left: 8-3-2 is (8-3)-2

bool is_digit(char c) { return c >= '0' && c <= '9'; }

// A linked stack of operators. Each node shows its operator and holds its precedence.
class OperatorStack {
 public:
  explicit OperatorStack(Tracer& t) : nodes_(t.nodes("operators", "list")) {}

  bool empty() const { return top_ == nullptr; }

  void push(char symbol, int position) {
    TracedNode* node = nodes_.create(precedence(symbol), std::string(1, symbol));
    if (top_ != nullptr) {
      node->set_next(top_);
    }
    top_ = node;
    nodes_.pointer("top", node);
    symbols_.push_back(symbol);
    positions_.push_back(position);
  }

  // Take the top operator off: its symbol and where it stands in the expression.
  std::pair<char, int> pop() {
    TracedNode* node = top_;
    top_ = node->next();
    nodes_.pointer("top", top_);
    nodes_.free(node);
    std::pair<char, int> popped{symbols_.back(), positions_.back()};
    symbols_.pop_back();
    positions_.pop_back();
    return popped;
  }

  int top_precedence() { return top_->value(); }

 private:
  TracedNodes nodes_;
  TracedNode* top_ = nullptr;
  std::vector<char> symbols_;  // the operators from bottom to top, untraced
  std::vector<int> positions_;  // and where each stands in the expression
};

// Read the infix expression once, left to right. Numbers go straight to the output; operators wait on the stack.
//
// An operator waits until one that binds less tightly arrives, so everything popped before
// it binds at least as tightly and belongs in the output first.
TracedText to_postfix(TracedText& expression, Tracer& t) {
  TracedText output = t.text("output", "");
  output.align(expression, 0);
  OperatorStack operators(t);

  auto pop_to_output = [&]() {
    auto [symbol, position] = operators.pop();
    output.append(std::string(1, symbol));
    expression.mark(position, "done");
  };

  for (int i = 0; i < expression.size(); i++) {
    expression.pointer("i", i);
    char token = expression.get(i);
    if (is_digit(token)) {
      output.append(std::string(1, token));
      expression.mark(i, "done");
    } else if (token == '(') {
      operators.push(token, i);
      expression.mark(i, "frontier");
    } else if (token == ')') {
      while (operators.top_precedence() != precedence('(')) {
        pop_to_output();
      }
      int opening = operators.pop().second;  // parentheses never reach the output
      expression.mark(opening, "rejected");
      expression.mark(i, "rejected");
    } else {
      int mine = precedence(token);
      while (!operators.empty()) {
        int above = operators.top_precedence();
        if (above < mine || (above == mine && token == kRightAssociative)) {
          break;
        }
        pop_to_output();
      }
      operators.push(token, i);
      expression.mark(i, "frontier");
    }
  }
  expression.pointer("i", -1);
  while (!operators.empty()) {
    pop_to_output();
  }
  return output;
}

int apply(char op, int a, int b) {
  if (op == '+') return a + b;
  if (op == '-') return a - b;
  if (op == '*') return a * b;
  int power = 1;  // '^': b is never negative
  for (int k = 0; k < b; k++) power *= a;
  return power;
}

// Evaluate postfix with a stack of values: a number is pushed; an operator pops two and pushes the result.
int evaluate(TracedText& postfix, Tracer& t) {
  TracedStack values = t.stack("values");
  for (int i = 0; i < postfix.size(); i++) {
    postfix.pointer("i", i);
    char token = postfix.get(i);
    if (is_digit(token)) {
      values.push(token - '0');
    } else {
      int b = values.pop();  // the right operand is on top
      int a = values.pop();
      values.push(apply(token, a, b));
    }
  }
  postfix.pointer("i", -1);
  return values.pop();
}

void run(const Json& input, Tracer& t) {
  t.legend("frontier", "On the stack");
  t.legend("done", "In the output");
  t.legend("rejected", "Dropped");
  TracedText expression = t.text("expression", input["expression"].as_string());
  t.note("Precedence: ^ binds tightest, then *, then + and -. Equal operators group to the left, except ^");
  TracedText postfix = to_postfix(expression, t);
  t.note("The postfix needs no parentheses and no precedence: evaluate it left to right with a stack of values");
  int result = evaluate(postfix, t);
  t.set("result", result);
}

ALGOVIZ_TOPIC("strings/shunting-yard", run)

}  // namespace
