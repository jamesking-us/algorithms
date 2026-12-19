// Symbolic execution: run a function on unknown inputs, fork at every branch that depends on them,
// carry the condition each path needs, drop paths whose condition nothing satisfies, and solve the
// condition of a path that reaches a failure to get an input that triggers it.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

std::string negated(const std::string& comparison) {
  if (comparison == "<") return ">=";
  if (comparison == ">=") return "<";
  if (comparison == ">") return "<=";
  if (comparison == "<=") return ">";
  if (comparison == "==") return "!=";
  if (comparison == "!=") return "==";
  throw std::invalid_argument("unknown comparison " + comparison);
}

bool holds(std::int64_t left, const std::string& comparison, std::int64_t right) {
  if (comparison == "<") return left < right;
  if (comparison == "<=") return left <= right;
  if (comparison == ">") return left > right;
  if (comparison == ">=") return left >= right;
  if (comparison == "==") return left == right;
  if (comparison == "!=") return left != right;
  throw std::invalid_argument("unknown comparison " + comparison);
}

std::string spaced(const Json& tokens) {
  std::string text;
  for (const Json& token : tokens.as_array()) {
    text += (text.empty() ? "" : " ") + token.as_string();
  }
  return text;
}

// One statement of the function, and the row of the table of code it is shown in.
//
// `kind` is "def" (target = expr), "if" (condition, then, otherwise), "while" (condition, then) or
// "fail". An expression is one operand or `operand op operand` with op one of + - *; a condition is
// `operand comparison operand`.
struct Statement {
  std::string kind;
  int row;
  std::string target;
  std::vector<std::string> tokens;
  std::vector<Statement> then;
  std::vector<Statement> otherwise;
};

std::vector<std::string> strings(const Json& items) {
  std::vector<std::string> out;
  for (const Json& item : items.as_array()) {
    out.push_back(item.as_string());
  }
  return out;
}

// Turn the statements of the input into Statement objects, adding a line of code for each. A line
// starts with one dot for each block it is nested in.
std::vector<Statement> parse(const Json& source, int depth, std::vector<std::string>& labels) {
  std::string indent;
  for (int d = 0; d < depth; d++) {
    indent += "· ";
  }
  std::vector<Statement> out;
  for (const Json& item : source.as_array()) {
    Statement statement;
    statement.row = static_cast<int>(labels.size());
    if (item.contains("def")) {
      statement.kind = "def";
      statement.target = item["def"].as_string();
      statement.tokens = strings(item["expr"]);
      labels.push_back(indent + statement.target + " = " + spaced(item["expr"]));
    } else if (item.contains("if")) {
      statement.kind = "if";
      statement.tokens = strings(item["if"]);
      labels.push_back(indent + "if " + spaced(item["if"]) + ":");
      statement.then = parse(item["then"], depth + 1, labels);
      if (item.contains("else") && item["else"].size() > 0) {
        labels.push_back(indent + "else:");
        statement.otherwise = parse(item["else"], depth + 1, labels);
      }
    } else if (item.contains("while")) {
      statement.kind = "while";
      statement.tokens = strings(item["while"]);
      labels.push_back(indent + "while " + spaced(item["while"]) + ":");
      statement.then = parse(item["do"], depth + 1, labels);
    } else {
      statement.kind = "fail";
      labels.push_back(indent + "fail()");
    }
    out.push_back(statement);
  }
  return out;
}

// A symbolic value: the coefficient of each input, then a constant. With inputs x and y, {2, -1, 3}
// is 2*x - y + 3 and {0, 0, 7} is the number 7.
using Linear = std::vector<int>;

// `left comparison right`, where each side is a linear expression over the inputs.
struct Constraint {
  Linear left;
  std::string comparison;
  Linear right;
};

// What the solver found: the first point that satisfies the constraints, if any, and how many do.
struct Solution {
  bool found;
  std::vector<int> point;
  int count;
};

// The statements still to do on a path: a stack of (statements, index of the next one).
using Work = std::vector<std::pair<const std::vector<Statement>*, int>>;

// The function, its inputs, and what the exploration has found so far.
class Explorer {
 public:
  Explorer(const Json& input, Tracer& t)
      : t_(t),
        inputs_(strings(input["inputs"])),
        lo_(static_cast<int>(input["domain"][0].as_int())),
        hi_(static_cast<int>(input["domain"][1].as_int())),
        unroll_(static_cast<int>(input["unroll"].as_int())),
        code_(make_table(input, t)),
        tree_(t.nodes("paths", "tree")),
        condition_(t.symbol_stack("path condition")) {}

  void run() {
    TracedNode* root = tree_.create(0, "start");
    Work work{{&body_, 0}};
    explore(work, root, 0);
  }

  int paths() const { return paths_; }
  int solver_calls() const { return solver_calls_; }
  int unroll() const { return unroll_; }
  int failures() const { return static_cast<int>(failures_.size()); }
  int cut() const { return static_cast<int>(std::count(outcomes_.begin(), outcomes_.end(), "cut")); }

 private:
  TracedGrid make_table(const Json& input, Tracer& t) {
    if (inputs_.empty() || inputs_.size() > 2) {
      throw std::invalid_argument("one or two inputs");
    }
    std::string header;
    for (const std::string& name : inputs_) {
      header += (header.empty() ? "" : ", ") + name;
    }
    std::vector<std::string> labels{"f(" + header + "):"};
    body_ = parse(input["body"], 0, labels);
    executed_.assign(labels.size(), 0);
    return t.table("code", labels, {"runs"});
  }

  // -- symbolic values -----------------------------------------------------------

  Linear constant(int value) const {
    Linear out(inputs_.size(), 0);
    out.push_back(value);
    return out;
  }

  static bool is_constant(const Linear& value) {
    return std::all_of(value.begin(), value.end() - 1, [](int c) { return c == 0; });
  }

  Linear operand(const std::string& token) const {
    const auto input = std::find(inputs_.begin(), inputs_.end(), token);
    if (input != inputs_.end()) {
      Linear value = constant(0);
      value[input - inputs_.begin()] = 1;
      return value;
    }
    const auto name = std::find(names_.begin(), names_.end(), token);
    if (name != names_.end()) {
      return values_[name - names_.begin()];
    }
    if (token[0] >= 'a' && token[0] <= 'z') {
      throw std::invalid_argument(token + " is read before it is written");
    }
    return constant(std::stoi(token));
  }

  // The symbolic value of `operand` or `operand op operand`.
  Linear evaluate(const std::vector<std::string>& tokens) const {
    Linear left = operand(tokens[0]);
    if (tokens.size() == 1) {
      return left;
    }
    const Linear right = operand(tokens[2]);
    if (tokens[1] == "+" || tokens[1] == "-") {
      const int sign = tokens[1] == "+" ? 1 : -1;
      for (std::size_t k = 0; k < left.size(); k++) {
        left[k] += sign * right[k];
      }
      return left;
    }
    if (tokens[1] == "*") {
      if (!is_constant(left) && !is_constant(right)) {
        throw std::invalid_argument("a product of two unknowns is not linear");
      }
      const int factor = is_constant(left) ? left.back() : right.back();
      Linear scaled = is_constant(left) ? right : left;
      for (int& c : scaled) {
        c *= factor;
      }
      return scaled;
    }
    throw std::invalid_argument("unknown operator " + tokens[1]);
  }

  // A linear expression as text, such as `x + 3` or `2*x - y`.
  std::string text(const Linear& value) const {
    std::string out;
    for (std::size_t k = 0; k < inputs_.size(); k++) {
      const int c = value[k];
      if (c == 0) {
        continue;
      }
      const std::string term = std::abs(c) == 1 ? inputs_[k] : std::to_string(std::abs(c)) + "*" + inputs_[k];
      if (out.empty()) {
        out = c > 0 ? term : "-" + term;
      } else {
        out += (c > 0 ? " + " : " - ") + term;
      }
    }
    const int c = value.back();
    if (out.empty()) {
      return std::to_string(c);
    }
    if (c > 0) {
      out += " + " + std::to_string(c);
    } else if (c < 0) {
      out += " - " + std::to_string(-c);
    }
    return out;
  }

  std::string describe(const Constraint& constraint) const {
    return text(constraint.left) + " " + constraint.comparison + " " + text(constraint.right);
  }

  // -- the solver ----------------------------------------------------------------

  bool satisfied(const std::vector<int>& point) const {
    for (const Constraint& constraint : constraints_) {
      std::int64_t left = constraint.left.back();
      std::int64_t right = constraint.right.back();
      for (std::size_t k = 0; k < point.size(); k++) {
        left += static_cast<std::int64_t>(constraint.left[k]) * point[k];
        right += static_cast<std::int64_t>(constraint.right[k]) * point[k];
      }
      if (!holds(left, constraint.comparison, right)) {
        return false;
      }
    }
    return true;
  }

  // Try every combination of input values in the domain, smallest first. Returns the first one that
  // satisfies the whole path condition (if any) and, if `count_all`, how many do.
  Solution solve(bool count_all) {
    solver_calls_++;
    Solution solution{false, {}, 0};
    std::vector<int> point(inputs_.size(), lo_);
    while (true) {
      if (satisfied(point)) {
        solution.count++;
        if (!solution.found) {
          solution.found = true;
          solution.point = point;
        }
        if (!count_all) {
          break;
        }
      }
      int k = static_cast<int>(point.size()) - 1;
      while (k >= 0 && point[k] == hi_) {
        point[k] = lo_;
        k--;
      }
      if (k < 0) {
        break;
      }
      point[k]++;
    }
    return solution;
  }

  // -- exploration ---------------------------------------------------------------

  // A path has ended at this node of the tree.
  void finish(TracedNode* node, const std::string& outcome, const std::string& state) {
    paths_++;
    t_.set("paths", paths_);
    outcomes_.push_back(outcome);
    node->note(outcome);
    node->mark(state);
  }

  // Add a constraint to the path condition and a child to the tree. If nothing in the domain
  // satisfies the condition any more, the path is dropped and nullptr is returned.
  TracedNode* branch(TracedNode* node, const std::string& field, const std::string& label,
                     const Constraint& constraint) {
    TracedNode* child = tree_.create(0, label);
    node->set_child(field, child);
    constraints_.push_back(constraint);
    condition_.push(describe(constraint));
    const Solution solution = solve(false);
    t_.set("solver calls", solver_calls_);
    if (!solution.found) {
      child->note("unsat");
      child->mark("rejected");
      leave();
      return nullptr;
    }
    return child;
  }

  // Back out of the branch taken last.
  void leave() {
    constraints_.pop_back();
    condition_.pop();
  }

  // Run the statements still to do on this path. `unrolled` counts the loop iterations taken so far
  // on this path.
  void explore(Work work, TracedNode* node, int unrolled) {
    while (!work.empty()) {
      const std::vector<Statement>& statements = *work.back().first;
      const int k = work.back().second;
      if (k == static_cast<int>(statements.size())) {
        work.pop_back();
        continue;
      }
      work.back().second = k + 1;
      const Statement& statement = statements[k];
      executed_[statement.row]++;
      code_.set(statement.row, 0, executed_[statement.row]);
      if (statement.kind == "def") {
        const Linear value = evaluate(statement.tokens);
        const auto known = std::find(names_.begin(), names_.end(), statement.target);
        if (known != names_.end()) {
          values_[known - names_.begin()] = value;
        } else {
          names_.push_back(statement.target);
          values_.push_back(value);
        }
        t_.set(statement.target, text(value));
        continue;
      }
      if (statement.kind == "fail") {
        const Solution solution = solve(true);
        t_.set("solver calls", solver_calls_);
        failures_.push_back(solution.point);
        finish(node, "BUG", "target");
        int total = 1;
        std::string found;
        for (std::size_t i = 0; i < inputs_.size(); i++) {
          total *= hi_ - lo_ + 1;
          found += (found.empty() ? "" : ", ") + inputs_[i] + " = " + std::to_string(solution.point[i]);
        }
        t_.note("fail() is reached. Solving the path condition gives " + found + "; " +
                std::to_string(solution.count) + " of the " + std::to_string(total) +
                " possible inputs take this path");
        return;
      }
      const Linear left = evaluate({statement.tokens[0]});
      const Linear right = evaluate({statement.tokens[2]});
      const std::string& comparison = statement.tokens[1];
      const bool loop = statement.kind == "while";
      if (is_constant(left) && is_constant(right)) {
        // Nothing unknown in the condition: only one way to go, and no fork.
        if (holds(left.back(), comparison, right.back())) {
          if (loop) {
            if (unrolled == unroll_) {
              finish(node, "cut", "frontier");
              return;
            }
            unrolled++;
            work.back().second = k;  // after the body, test the condition again
          }
          work.emplace_back(&statement.then, 0);
        } else if (!loop) {
          work.emplace_back(&statement.otherwise, 0);
        }
        continue;
      }
      const std::vector<std::string> names = names_;
      const std::vector<Linear> values = values_;
      Work below(work.begin(), work.end() - 1);
      TracedNode* child = branch(node, "0", statement.tokens[0] + comparison + statement.tokens[2],
                                 Constraint{left, comparison, right});
      if (child != nullptr) {
        if (loop && unrolled == unroll_) {
          finish(child, "cut", "frontier");
        } else {
          Work taken = below;
          taken.emplace_back(&statements, loop ? k : k + 1);
          taken.emplace_back(&statement.then, 0);
          explore(taken, child, loop ? unrolled + 1 : unrolled);
        }
        leave();
      }
      for (std::size_t i = 0; i < names_.size(); i++) {  // the other branch starts from the values at the fork
        if (i >= names.size()) {
          t_.set(names_[i], nullptr);
        } else if (values_[i] != values[i]) {
          t_.set(names[i], text(values[i]));
        }
      }
      names_ = names;
      values_ = values;
      child = branch(node, "1", statement.tokens[0] + negated(comparison) + statement.tokens[2],
                     Constraint{left, negated(comparison), right});
      if (child != nullptr) {
        below.emplace_back(&statements, k + 1);
        below.emplace_back(&statement.otherwise, 0);
        explore(below, child, unrolled);
        leave();
      }
      return;
    }
    finish(node, "ok", "done");
  }

  Tracer& t_;
  std::vector<std::string> inputs_;
  int lo_;
  int hi_;
  int unroll_;
  std::vector<Statement> body_;
  std::vector<int> executed_;
  TracedGrid code_;
  TracedNodes tree_;
  TracedSymbolStack condition_;
  std::vector<Constraint> constraints_;
  std::vector<std::string> names_;  // the variables assigned so far on this path, and their values
  std::vector<Linear> values_;
  int paths_ = 0;
  int solver_calls_ = 0;
  std::vector<std::vector<int>> failures_;  // an input for each path that reaches fail()
  std::vector<std::string> outcomes_;       // how each path ended
};

void run(const Json& input, Tracer& t) {
  t.legend("done", "Ends normally");
  t.legend("target", "Reaches fail()");
  t.legend("rejected", "No input takes this path");
  t.legend("frontier", "Cut off: loop limit reached");
  Explorer explorer(input, t);
  explorer.run();
  std::string summary = std::to_string(explorer.paths()) + " paths explored with " +
                        std::to_string(explorer.solver_calls()) + " solver calls; " +
                        std::to_string(explorer.failures()) + " reach fail()";
  if (explorer.cut() > 0) {
    summary += "; " + std::to_string(explorer.cut()) + " cut off after " + std::to_string(explorer.unroll()) +
               " loop iterations, so longer runs were not examined";
  }
  t.note(summary);
}

ALGOVIZ_TOPIC("developer-tools/symbolic-execution", run)

}  // namespace
