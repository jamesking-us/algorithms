// Pratt parsing: one loop parses every operator. Each operator has a left and a right binding
// power; the loop keeps extending the expression on its left while the next operator binds at
// least as tightly as the caller asked for. The tree is then compiled to the bytecode of a stack
// machine, which runs it.
//
// Expressions hold whole numbers, + - * ^, prefix minus, parentheses and calls of max, min and abs.
#include <cctype>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int LEFT = 0, RIGHT = 1;  // the columns of the binding power table
const std::vector<std::string> ROWS = {"+ -", "*", "^", "prefix -", "call ("};
const int ADD = 0, MUL = 1, POW = 2, PREFIX = 3, CALL = 4;
const std::pair<int, int> POWERS[] = {{10, 11}, {20, 21}, {31, 30}, {0, 25}, {40, 0}};  // ^ binds right to left: its right power is lower

std::string opcode(const std::string& op) {
  if (op == "+") return "add";
  if (op == "-") return "sub";
  if (op == "*") return "mul";
  return "pow";
}

bool is_number(const std::string& token) { return !token.empty() && std::isdigit(static_cast<unsigned char>(token[0])); }
bool is_name(const std::string& token) { return !token.empty() && std::isalpha(static_cast<unsigned char>(token[0])); }

struct Token {
  std::string text;
  int start;
  int end;  // inclusive
};

// The tokens of the source, each with where it starts and ends (inclusive).
std::vector<Token> tokenize(const std::string& source) {
  std::vector<Token> tokens;
  std::size_t i = 0;
  while (i < source.size()) {
    std::size_t start = i;
    unsigned char ch = static_cast<unsigned char>(source[i]);
    if (ch == ' ') {
      i++;
      continue;
    }
    if (std::isdigit(ch)) {
      while (i < source.size() && std::isdigit(static_cast<unsigned char>(source[i]))) i++;
    } else if (std::isalpha(ch)) {
      while (i < source.size() && std::isalpha(static_cast<unsigned char>(source[i]))) i++;
    } else {
      i++;
    }
    tokens.push_back({source.substr(start, i - start), static_cast<int>(start), static_cast<int>(i) - 1});
  }
  return tokens;
}

// Parses the tokens into a tree of nodes, reading binding powers from the table.
class Parser {
 public:
  Parser(TracedText& text, TracedGrid& powers, Tracer& t)
      : text_(&text), powers_(&powers), t_(&t), tokens_(tokenize(text.str())), tree(t.nodes("tree", "tree")) {}

  TracedNode* parse() {
    TracedNode* root = expression(0);
    if (next_ < tokens_.size()) throw std::runtime_error("unexpected " + peek() + " after the expression");
    text_->range("token", 1, 0);
    return root;
  }

  std::map<int, std::string> kinds;   // what each node of the tree stands for, by node id
  std::map<int, std::string> labels;  // and the text it shows

 private:
  std::string peek() const { return next_ < tokens_.size() ? tokens_[next_].text : ""; }

  // Consume the next token and show it consumed.
  std::string take() {
    const Token& token = tokens_[next_];
    next_++;
    text_->range("token", token.start, token.end);
    for (int i = token.start; i <= token.end; i++) text_->mark(i, "done");
    return token.text;
  }

  void expect(const std::string& token) {
    if (peek() != token) throw std::runtime_error("expected " + token);
    take();
  }

  TracedNode* node(const std::string& kind, const std::string& label, int value,
                   const std::vector<TracedNode*>& children) {
    TracedNode* made = tree.create(value, label);
    kinds[made->id()] = kind;
    labels[made->id()] = label;
    if (!children.empty()) made->set_children(children);
    return made;
  }

  // Parse an expression whose operators all bind at least `min_power` tightly to their left.
  TracedNode* expression(int min_power) {
    t_->enter("expression", {{"min_power", min_power}});
    std::string token = take();
    // The token that starts an expression: a number, a name, a prefix minus or an opening parenthesis.
    TracedNode* left = nullptr;
    if (is_number(token)) {
      left = node("number", token, std::stoi(token), {});
    } else if (is_name(token)) {
      left = node("name", token, 0, {});
    } else if (token == "-") {
      int power = powers_->get(PREFIX, RIGHT);
      TracedNode* negation = node("neg", "neg", 0, {});
      TracedNode* operand = expression(power);
      negation->set_children({operand});
      left = negation;
    } else if (token == "(") {
      left = expression(0);
      expect(")");
    } else {
      throw std::runtime_error("unexpected " + token);
    }
    // Operators that follow: each takes what is on its left if it binds tightly enough.
    while (peek() == "+" || peek() == "-" || peek() == "*" || peek() == "^" || peek() == "(") {
      std::string op = peek();
      int row = op == "(" ? CALL : (op == "+" || op == "-" ? ADD : (op == "*" ? MUL : POW));
      int power = powers_->get(row, LEFT);
      if (power < min_power) {
        // The operator waiting in the caller binds more tightly: it takes `left`.
        t_->note(op + " binds with " + std::to_string(power) + " < " + std::to_string(min_power) +
                 ": return, and the operator before takes the operand");
        break;
      }
      take();
      if (op == "(") {
        TracedNode* call = node("call", labels[left->id()] + "()", 0, {left});
        std::vector<TracedNode*> arguments = {left};
        if (peek() != ")") {
          arguments.push_back(expression(0));
          call->set_children(arguments);
          while (peek() == ",") {
            take();
            arguments.push_back(expression(0));
            call->set_children(arguments);
          }
        }
        expect(")");
        left = call;
      } else {
        int right_power = powers_->get(row, RIGHT);
        TracedNode* binary = node("binary", op, 0, {left});
        TracedNode* right = expression(right_power);
        binary->set_children({left, right});
        left = binary;
      }
    }
    t_->exit();
    return left;
  }

  TracedText* text_;
  TracedGrid* powers_;
  Tracer* t_;
  std::vector<Token> tokens_;
  std::size_t next_ = 0;

 public:
  TracedNodes tree;
};

struct Instruction {
  std::string op;
  int argument;
};

// Append an instruction: its operation and, for push and calls, its argument.
void emit(TracedGrid& code, std::vector<Instruction>& program, const std::string& op, int argument) {
  int row = code.add_row(std::to_string(program.size()));
  code.set_text(row, 0, op);
  if (op == "push" || op == "max" || op == "min" || op == "abs") code.set(row, 1, argument);
  program.push_back({op, argument});
}

// Post-order: the code of the operands, then the instruction that combines them.
void compile_tree(TracedNode* node, Parser& parser, TracedGrid& code, std::vector<Instruction>& program) {
  const std::string& kind = parser.kinds[node->id()];
  const std::vector<TracedNode*>& children = node->children();
  if (kind == "number") {
    emit(code, program, "push", node->peek());
  } else if (kind == "neg") {
    compile_tree(children[0], parser, code, program);
    emit(code, program, "neg", 0);
  } else if (kind == "binary") {
    compile_tree(children[0], parser, code, program);
    compile_tree(children[1], parser, code, program);
    emit(code, program, opcode(parser.labels[node->id()]), 0);
  } else if (kind == "call") {
    for (std::size_t i = 1; i < children.size(); i++) compile_tree(children[i], parser, code, program);
    children[0]->mark("path");  // the name of the function, compiled into the call instruction
    emit(code, program, parser.labels[children[0]->id()], static_cast<int>(children.size()) - 1);
  } else {
    throw std::runtime_error(parser.labels[node->id()] + " is not called");
  }
  node->mark("path");
}

int power(int base, int exponent) {
  int result = 1;
  for (int k = 0; k < exponent; k++) result *= base;
  return result;
}

// Run the bytecode: every instruction takes its operands off the stack and pushes its result.
int execute(TracedGrid& code, const std::vector<Instruction>& program, Tracer& t) {
  TracedStack stack = t.stack("stack");
  for (int pc = 0; pc < static_cast<int>(program.size()); pc++) {
    if (pc > 0) code.mark(pc - 1, 0, "done");
    code.mark(pc, 0, "active");
    const Instruction& instruction = program[static_cast<std::size_t>(pc)];
    const std::string& op = instruction.op;
    if (op == "push") {
      stack.push(instruction.argument);
    } else if (op == "neg") {
      int value = stack.pop();
      stack.push(-value);
    } else if (op == "max" || op == "min" || op == "abs") {
      int best = stack.pop();
      for (int k = 0; k < instruction.argument - 1; k++) {
        int value = stack.pop();
        if ((op == "max" && value > best) || (op == "min" && value < best)) best = value;
      }
      if (op == "abs" && best < 0) best = -best;
      stack.push(best);
    } else {
      int b = stack.pop();  // the right operand is on top
      int a = stack.pop();
      if (op == "add") {
        stack.push(a + b);
      } else if (op == "sub") {
        stack.push(a - b);
      } else if (op == "mul") {
        stack.push(a * b);
      } else {
        stack.push(power(a, b));
      }
    }
  }
  code.mark(static_cast<int>(program.size()) - 1, 0, "done");
  return stack.pop();
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Read");
  t.legend("path", "Compiled");
  TracedGrid powers = t.table("binding powers", ROWS, {"left", "right"});
  for (int row = 0; row < static_cast<int>(ROWS.size()); row++) {
    auto [left, right] = POWERS[row];
    if (row == PREFIX) {
      powers.set_text(row, LEFT, "-");
    } else {
      powers.set(row, LEFT, left);
    }
    if (row == CALL) {
      powers.set_text(row, RIGHT, "-");
    } else {
      powers.set(row, RIGHT, right);
    }
  }
  TracedText text = t.text("source", input["expression"].as_string());
  Parser parser(text, powers, t);
  TracedNode* root = parser.parse();
  t.note("Compile the tree in post-order: operands first, then the operation that uses them");
  TracedGrid code = t.table("bytecode", std::vector<std::string>{}, {"op", "arg"});
  std::vector<Instruction> program;
  compile_tree(root, parser, code, program);
  int result = execute(code, program, t);
  t.set("result", result);
}

ALGOVIZ_TOPIC("strings/pratt-parsing", run)

}  // namespace
