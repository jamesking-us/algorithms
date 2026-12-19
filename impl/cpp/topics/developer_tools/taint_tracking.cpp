// Taint tracking: mark what untrusted sources return, carry the mark through assignments, joins and
// calls without running the program, and report every path by which it reaches a call that acts. One
// real run of the program then shows which of the reported flows actually happen.
#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// A variable (its column in the table), a number, or a piece of text.
struct Operand {
  int variable;               // -1 for a literal
  std::optional<int> number;  // empty for a variable or for text
};

// One statement and its row in the table of code.
//
// `kind` is "def" (target = operand, or target = operand + operand), "call" (a call, with or without
// a target) or "if" (`operand comparison operand`, then, otherwise).
struct Statement {
  std::string kind;
  int row;
  int target = -1;
  std::string callee;
  std::vector<Operand> operands;
  std::string comparison;
  std::vector<Statement> then;
  std::vector<Statement> otherwise;
};

// A helper function: parameters, body and the variable it returns.
struct Function {
  std::string name;
  std::vector<int> params;
  std::vector<int> locals;
  std::vector<Statement> body;
  int result = -1;
  int header_row = -1;
  int return_row = -1;
};

bool contains(const std::vector<std::string>& names, const std::string& name) {
  return std::find(names.begin(), names.end(), name) != names.end();
}

std::vector<std::string> strings(const Json& items) {
  std::vector<std::string> out;
  for (const Json& item : items.as_array()) {
    out.push_back(item.as_string());
  }
  return out;
}

std::string joined(const std::vector<std::string>& parts, const std::string& separator) {
  std::string text;
  for (std::size_t k = 0; k < parts.size(); k++) {
    text += (k == 0 ? "" : separator) + parts[k];
  }
  return text;
}

// A main body and helper functions, turned into statements, lines of code and variables.
class Program {
 public:
  explicit Program(const Json& input)
      : sources(strings(input["sources"])), sanitisers(strings(input["sanitisers"])), sinks(strings(input["sinks"])) {
    const bool helpers = input.contains("functions");
    if (helpers) {
      for (const Json& spec : input["functions"].as_array()) {
        Function function;
        function.name = spec["name"].as_string();
        functions.push_back(function);
      }
    }
    body = parse(input["body"], -1, 0);
    for (int k = 0; k < static_cast<int>(functions.size()); k++) {
      const Json& spec = input["functions"][k];
      Function& function = functions[k];
      function.header_row = static_cast<int>(labels.size());
      labels.push_back("def " + function.name + "(" + joined(strings(spec["params"]), ", ") + "):");
      for (const Json& name : spec["params"].as_array()) {
        function.params.push_back(variable(name.as_string(), k));
      }
      function.body = parse(spec["body"], k, 1);
      function.result = variable(spec["result"].as_string(), k);
      function.return_row = static_cast<int>(labels.size());
      labels.push_back("  return " + spec["result"].as_string());
      for (int v = 0; v < static_cast<int>(variables.size()); v++) {
        if (scope[v] == k) {
          function.locals.push_back(v);
        }
      }
    }
    for (std::size_t row = 0; row < labels.size(); row++) {
      labels[row] = std::to_string(row + 1) + ": " + labels[row];
    }
  }

  const Function* function(const std::string& name) const {
    for (const Function& function : functions) {
      if (function.name == name) {
        return &function;
      }
    }
    return nullptr;
  }

  // The number of the taint label that the source called on a line gives out.
  int label_of(int row) const {
    return static_cast<int>(std::find(source_rows.begin(), source_rows.end(), row) - source_rows.begin());
  }

  std::vector<std::string> sources;
  std::vector<std::string> sanitisers;
  std::vector<std::string> sinks;
  std::vector<std::string> labels;     // the lines of code
  std::vector<std::string> variables;  // the columns: every variable of the main body, then of each function
  std::vector<int> scope;              // which function each variable belongs to, -1 for the main body
  std::vector<int> source_rows;        // the lines that call a source; taint label k comes from source_rows[k]
  std::vector<Function> functions;
  std::vector<Statement> body;

 private:
  // The column of a variable, adding one the first time the name is met in its scope.
  int variable(const std::string& name, int in_scope) {
    for (std::size_t v = 0; v < variables.size(); v++) {
      if (variables[v] == name && scope[v] == in_scope) {
        return static_cast<int>(v);
      }
    }
    variables.push_back(name);
    scope.push_back(in_scope);
    return static_cast<int>(variables.size()) - 1;
  }

  Operand operand(const std::string& token, int in_scope) {
    if (token[0] >= 'a' && token[0] <= 'z') {
      return {variable(token, in_scope), std::nullopt};
    }
    if (token[0] == '-' || (token[0] >= '0' && token[0] <= '9')) {
      return {-1, std::stoi(token)};
    }
    return {-1, std::nullopt};
  }

  std::vector<Statement> parse(const Json& source, int in_scope, int depth) {
    const std::string indent(static_cast<std::size_t>(2 * depth), ' ');
    std::vector<Statement> out;
    for (const Json& item : source.as_array()) {
      Statement statement;
      statement.row = static_cast<int>(labels.size());
      if (item.contains("if")) {
        statement.kind = "if";
        const std::vector<std::string> condition = strings(item["if"]);
        statement.operands.push_back(operand(condition[0], in_scope));
        statement.operands.push_back(operand(condition[2], in_scope));
        statement.comparison = condition[1];
        labels.push_back(indent + "if " + joined(condition, " ") + ":");
        statement.then = parse(item["then"], in_scope, depth + 1);
        if (item.contains("else") && item["else"].size() > 0) {
          labels.push_back(indent + "else:");
          statement.otherwise = parse(item["else"], in_scope, depth + 1);
        }
      } else if (item.contains("call")) {
        statement.kind = "call";
        statement.callee = item["call"].as_string();
        const std::vector<std::string> arguments = strings(item["args"]);
        for (const std::string& token : arguments) {
          statement.operands.push_back(operand(token, in_scope));
        }
        std::string text = statement.callee + "(" + joined(arguments, ", ") + ")";
        if (item.contains("def")) {
          text = item["def"].as_string() + " = " + text;
        }
        if (contains(sources, statement.callee)) {
          source_rows.push_back(statement.row);
        }
        labels.push_back(indent + text);
        if (item.contains("def")) {
          statement.target = variable(item["def"].as_string(), in_scope);
        }
      } else {
        statement.kind = "def";
        const std::vector<std::string> tokens = strings(item["expr"]);
        for (std::size_t k = 0; k < tokens.size(); k += 2) {
          statement.operands.push_back(operand(tokens[k], in_scope));
        }
        labels.push_back(indent + item["def"].as_string() + " = " + joined(tokens, " "));
        statement.target = variable(item["def"].as_string(), in_scope);
      }
      out.push_back(statement);
    }
    return out;
  }
};

// Follow taint through the program text. Both arms of every `if` are followed, and what either
// leaves tainted stays tainted after it.
//
// state[v][k] says how taint label k reached variable v: the number of the last step of its route, or
// -1 if it has not. A step is a cell of the table, and the step before it.
class StaticAnalysis {
 public:
  StaticAnalysis(const Program& program, TracedGrid& table, TracedGrid& flows, Tracer& t)
      : program_(program),
        table_(table),
        flows_(flows),
        t_(t),
        count_(static_cast<int>(program.source_rows.size())),
        state_(program.variables.size(), std::vector<int>(program.source_rows.size(), -1)) {}

  void block(const std::vector<Statement>& statements) {
    for (const Statement& statement : statements) {
      if (statement.kind == "def") {
        assign(statement.row, statement.target, statement.operands);
      } else if (statement.kind == "call") {
        call(statement);
      } else {
        const std::vector<std::vector<int>> before = state_;
        block(statement.then);
        const std::vector<std::vector<int>> after_then = state_;
        state_ = before;
        block(statement.otherwise);
        for (std::size_t v = 0; v < state_.size(); v++) {  // tainted after the `if` when tainted at the end of either arm
          for (int k = 0; k < count_; k++) {
            if (after_then[v][k] != -1) {
              state_[v][k] = after_then[v][k];
            }
          }
        }
      }
    }
  }

  std::vector<std::pair<int, int>> found;  // the flows reported: (label, row of the sink)

 private:
  int step(int row, int column, int before) {
    step_row_.push_back(row);
    step_column_.push_back(column);
    step_before_.push_back(before);
    return static_cast<int>(step_row_.size()) - 1;
  }

  // Write which sources taint variable v into its cell on a line.
  void show(int row, int v) {
    std::string numbers;
    for (int k = 0; k < count_; k++) {
      if (state_[v][k] != -1) {
        numbers += (numbers.empty() ? "" : ",") + std::to_string(k + 1);
      }
    }
    if (!numbers.empty()) {
      table_.set_text(row, v, "S" + numbers);
      table_.mark(row, v, "target");
    } else {
      table_.set_text(row, v, "ok");
      table_.mark(row, v, "done");
    }
  }

  // The target carries every label that some operand carries.
  void assign(int row, int target, const std::vector<Operand>& operands) {
    std::vector<int> merged(count_, -1);
    for (const Operand& operand : operands) {
      if (operand.variable != -1) {
        for (int k = 0; k < count_; k++) {
          if (merged[k] == -1 && state_[operand.variable][k] != -1) {
            merged[k] = step(row, target, state_[operand.variable][k]);
          }
        }
      }
    }
    state_[target] = merged;
    show(row, target);
  }

  // A sink is called: each label on an argument is a flow from its source to here.
  void report(const Statement& statement) {
    for (const Operand& operand : statement.operands) {
      if (operand.variable == -1) {
        continue;
      }
      show(statement.row, operand.variable);
      for (int k = 0; k < count_; k++) {
        int last = state_[operand.variable][k];
        const std::pair<int, int> flow{k, statement.row};
        if (last == -1 || std::find(found.begin(), found.end(), flow) != found.end()) {
          continue;
        }
        found.push_back(flow);
        std::vector<int> rows;
        while (last != -1) {
          table_.mark(step_row_[last], step_column_[last], "path");
          rows.push_back(step_row_[last]);
          last = step_before_[last];
        }
        std::reverse(rows.begin(), rows.end());
        std::string route;
        for (int row : rows) {
          route += std::to_string(row + 1) + " > ";
        }
        route += std::to_string(statement.row + 1);
        const int row =
            flows_.add_row("S" + std::to_string(k + 1) + " to " + statement.callee + "(): lines " + route);
        flows_.set(row, 0, static_cast<int>(rows.size()));
        t_.note("Flow: what the source on line " + std::to_string(program_.source_rows[k] + 1) +
                " returned can reach " + statement.callee + "() on line " + std::to_string(statement.row + 1));
      }
    }
  }

  void call(const Statement& statement) {
    const int row = statement.row;
    if (contains(program_.sources, statement.callee)) {
      if (statement.target != -1) {
        const int k = program_.label_of(row);
        state_[statement.target].assign(count_, -1);
        state_[statement.target][k] = step(row, statement.target, -1);
        show(row, statement.target);
      }
      return;
    }
    if (contains(program_.sinks, statement.callee)) {
      report(statement);
    }
    const Function* function = program_.function(statement.callee);
    if (function != nullptr) {
      if (contains(calling_, function->name)) {
        throw std::invalid_argument("recursion is not supported");
      }
      calling_.push_back(function->name);
      std::vector<std::vector<int>> arriving;
      for (const Operand& operand : statement.operands) {  // read every argument before any parameter is written
        arriving.push_back(operand.variable == -1 ? std::vector<int>(count_, -1) : state_[operand.variable]);
      }
      for (int v : function->locals) {
        state_[v].assign(count_, -1);
      }
      for (std::size_t p = 0; p < function->params.size(); p++) {
        const int parameter = function->params[p];
        for (int k = 0; k < count_; k++) {
          const int before = arriving[p][k];
          state_[parameter][k] = before == -1 ? -1 : step(function->header_row, parameter, before);
        }
        show(function->header_row, parameter);
      }
      block(function->body);
      show(function->return_row, function->result);
      calling_.pop_back();
      if (statement.target != -1) {
        assign(row, statement.target, {Operand{function->result, std::nullopt}});
      }
      return;
    }
    if (statement.target == -1) {
      return;
    }
    if (contains(program_.sanitisers, statement.callee) || contains(program_.sinks, statement.callee)) {
      state_[statement.target].assign(count_, -1);  // whatever went in, the result is clean
      show(row, statement.target);
    } else {
      assign(row, statement.target, statement.operands);  // an unknown function: assume the worst
    }
  }

  const Program& program_;
  TracedGrid& table_;
  TracedGrid& flows_;
  Tracer& t_;
  int count_;
  std::vector<int> step_row_;
  std::vector<int> step_column_;
  std::vector<int> step_before_;
  std::vector<std::vector<int>> state_;
  std::vector<std::string> calling_;
};

// Execute the program once, with a set of taint labels beside every value.
//
// A value is a number, or nothing for text, whose content is not modelled.
class Run {
 public:
  Run(const Program& program, TracedGrid& table)
      : program_(program),
        table_(table),
        ran_(static_cast<int>(program.variables.size())),
        value_(program.variables.size()),
        taint_(program.variables.size(), 0) {}

  void block(const std::vector<Statement>& statements) {
    for (const Statement& statement : statements) {
      table_.set_text(statement.row, ran_, "✓");
      if (statement.kind == "if") {
        block(compare(statement) ? statement.then : statement.otherwise);
        continue;
      }
      std::optional<int> value;
      int taint = 0;
      for (std::size_t k = 0; k < statement.operands.size(); k++) {
        const Operand& operand = statement.operands[k];
        const std::optional<int> number = read(operand);
        taint |= operand.variable == -1 ? 0 : taint_[operand.variable];
        if (statement.kind == "def") {  // a sum of numbers is a number; anything else is text
          if (k == 0) {
            value = number;
          } else if (value && number) {
            value = *value + *number;
          } else {
            value = std::nullopt;
          }
        }
      }
      if (statement.kind == "call") {
        const Function* function = program_.function(statement.callee);
        if (contains(program_.sources, statement.callee)) {
          taint = 1 << program_.label_of(statement.row);
        } else if (contains(program_.sinks, statement.callee)) {
          for (int k = 0; k < static_cast<int>(program_.source_rows.size()); k++) {
            const std::pair<int, int> flow{k, statement.row};
            if ((taint >> k & 1) != 0 && std::find(happened.begin(), happened.end(), flow) == happened.end()) {
              happened.push_back(flow);
            }
          }
          taint = 0;
        } else if (contains(program_.sanitisers, statement.callee)) {
          taint = 0;
        } else if (function != nullptr) {
          depth_++;
          if (depth_ > 20) {
            throw std::invalid_argument("recursion is not supported");
          }
          std::vector<std::optional<int>> values;
          std::vector<int> taints;
          for (const Operand& operand : statement.operands) {
            values.push_back(read(operand));
            taints.push_back(operand.variable == -1 ? 0 : taint_[operand.variable]);
          }
          for (std::size_t p = 0; p < function->params.size(); p++) {
            value_[function->params[p]] = values[p];
            taint_[function->params[p]] = taints[p];
          }
          table_.set_text(function->header_row, ran_, "✓");
          block(function->body);
          table_.set_text(function->return_row, ran_, "✓");
          value = value_[function->result];
          taint = taint_[function->result];
          depth_--;
        }
      }
      if (statement.target != -1) {
        value_[statement.target] = value;
        taint_[statement.target] = taint;
      }
    }
  }

  std::vector<std::pair<int, int>> happened;  // (label, row of the sink) for every tainted sink call

 private:
  // The value of an operand: a number, or nothing for text.
  std::optional<int> read(const Operand& operand) const {
    return operand.variable == -1 ? operand.number : value_[operand.variable];
  }

  bool compare(const Statement& statement) const {
    const std::optional<int> left = read(statement.operands[0]);
    const std::optional<int> right = read(statement.operands[1]);
    if (!left || !right) {
      throw std::invalid_argument("a condition must compare numbers");
    }
    if (statement.comparison == "==") return *left == *right;
    if (statement.comparison == "!=") return *left != *right;
    if (statement.comparison == "<") return *left < *right;
    if (statement.comparison == ">") return *left > *right;
    throw std::invalid_argument("unknown comparison " + statement.comparison);
  }

  const Program& program_;
  TracedGrid& table_;
  int ran_;  // the column that shows which lines ran
  std::vector<std::optional<int>> value_;
  std::vector<int> taint_;  // bit k is set when label k is on the value
  int depth_ = 0;
};

void run(const Json& input, Tracer& t) {
  t.legend("target", "Tainted");
  t.legend("done", "Clean");
  t.legend("path", "On a reported flow");
  t.legend("visited", "Did not happen in the run");
  const Program program(input);
  std::vector<std::string> columns = program.variables;
  columns.push_back("ran");
  TracedGrid table = t.table("code", program.labels, columns);
  TracedGrid flows = t.table("flows", {}, {"steps", "in the run"});
  StaticAnalysis analysis(program, table, flows, t);
  analysis.block(program.body);
  if (analysis.found.empty()) {
    t.note("No tainted value reaches a sink on any path through the program");
  }
  t.note("Now one real run of the program, to see which lines execute and what the sinks really receive");
  Run real(program, table);
  real.block(program.body);
  int confirmed = 0;
  for (int k = 0; k < static_cast<int>(analysis.found.size()); k++) {
    if (std::find(real.happened.begin(), real.happened.end(), analysis.found[k]) != real.happened.end()) {
      confirmed++;
      flows.set_text(k, 1, "yes");
      flows.mark(k, 1, "target");
    } else {
      flows.set_text(k, 1, "no");
      flows.mark(k, 1, "visited");
    }
  }
  t.set("flows reported", static_cast<int>(analysis.found.size()));
  t.set("flows in the run", confirmed);
  if (confirmed < static_cast<int>(analysis.found.size())) {
    t.note("A reported flow did not happen: the analysis follows both arms of every branch, whatever the "
           "condition says. It may raise a false alarm, but it does not miss a flow");
  }
}

ALGOVIZ_TOPIC("developer-tools/taint-tracking", run)

}  // namespace
