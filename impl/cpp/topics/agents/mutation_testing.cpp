// Mutation testing: to find out how good a test suite is, break the code on purpose and see whether the
// tests notice. Each mutant is the function with one small change: one operator swapped or one constant
// moved by one. A mutant is killed if some test fails on it, and survives if every test still passes; the
// share of mutants killed is the mutation score.
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr std::size_t RESULT = 0;  // the columns of the program table
constexpr std::size_t LEFT = 1;
constexpr std::size_t OP = 2;
constexpr std::size_t RIGHT = 3;
constexpr std::size_t ELSE = 4;

using Program = std::vector<std::vector<std::string>>;

struct Test {
  std::vector<int> args;
  int expect;
};

struct Change {
  int line;
  int column;
  std::string text;
};

// The near relatives each operator is swapped for.
std::vector<std::string> swaps(const std::string& op) {
  if (op == "<") return {"<=", ">="};
  if (op == "<=") return {"<", ">"};
  if (op == ">") return {">=", "<="};
  if (op == ">=") return {">", "<"};
  if (op == "==") return {"!="};
  if (op == "!=") return {"=="};
  if (op == "+") return {"-"};
  if (op == "-") return {"+"};
  if (op == "*") return {"+"};
  return {};
}

// Constants are written as digits, perhaps with a minus sign; anything else names a variable.
bool is_number(const std::string& text) { return text[0] == '-' || (text[0] >= '0' && text[0] <= '9'); }

int value(const std::string& text, const std::map<std::string, int>& values) {
  return is_number(text) ? std::stoi(text) : values.at(text);
}

// Run the program on one input. Each line is [result, left, op, right] or, for a choice,
// [result, condition, "?", if true, if false]. The value of the last line is returned.
int evaluate(const Program& program, const std::vector<std::string>& names, const std::vector<int>& args) {
  std::map<std::string, int> values;
  for (std::size_t i = 0; i < names.size(); i++) values[names[i]] = args[i];
  int last = 0;
  for (const std::vector<std::string>& line : program) {
    const int left = value(line[LEFT], values);
    const std::string& op = line[OP];
    if (op == "?") {
      last = left != 0 ? value(line[RIGHT], values) : value(line[ELSE], values);
    } else {
      const int right = value(line[RIGHT], values);
      if (op == "+") {
        last = left + right;
      } else if (op == "-") {
        last = left - right;
      } else if (op == "*") {
        last = left * right;
      } else if (op == "<") {
        last = left < right ? 1 : 0;
      } else if (op == "<=") {
        last = left <= right ? 1 : 0;
      } else if (op == ">") {
        last = left > right ? 1 : 0;
      } else if (op == ">=") {
        last = left >= right ? 1 : 0;
      } else if (op == "==") {
        last = left == right ? 1 : 0;
      } else {
        last = left != right ? 1 : 0;
      }
    }
    values[line[RESULT]] = last;
  }
  return last;
}

// Every single change to try, as (line, column, new text): each operator replaced by its near relatives,
// and each constant moved up and down by one.
std::vector<Change> mutations(const Program& program) {
  std::vector<Change> changes;
  for (int at = 0; at < static_cast<int>(program.size()); at++) {
    const std::vector<std::string>& line = program[static_cast<std::size_t>(at)];
    for (const std::string& other : swaps(line[OP])) changes.push_back({at, static_cast<int>(OP), other});
    for (std::size_t column = LEFT; column < line.size(); column++) {
      if (column != OP && is_number(line[column])) {
        changes.push_back({at, static_cast<int>(column), std::to_string(std::stoi(line[column]) + 1)});
        changes.push_back({at, static_cast<int>(column), std::to_string(std::stoi(line[column]) - 1)});
      }
    }
  }
  return changes;
}

// The number of the first test the program fails, or -1 if it passes them all.
int first_failure(const Program& program, const std::vector<std::string>& names, const std::vector<Test>& tests) {
  for (int k = 0; k < static_cast<int>(tests.size()); k++) {
    const Test& test = tests[static_cast<std::size_t>(k)];
    if (evaluate(program, names, test.args) != test.expect) return k;
  }
  return -1;
}

// Run the suite on every mutant. Return how many were killed and how many there were.
std::pair<int, int> mutation_score(Program& program, const std::vector<std::string>& names,
                                   const std::vector<Test>& tests, TracedGrid& code, TracedGrid& results,
                                   Tracer& t) {
  int killed = 0;
  const std::vector<Change> changes = mutations(program);
  const int verdict = static_cast<int>(tests.size());
  for (int number = 0; number < static_cast<int>(changes.size()); number++) {
    const Change& change = changes[static_cast<std::size_t>(number)];
    std::string& cell = program[static_cast<std::size_t>(change.line)][static_cast<std::size_t>(change.column)];
    const std::string original = cell;
    cell = change.text;  // make the mutant
    code.set_text(change.line, change.column, change.text);
    code.mark(change.line, change.column, "pivot");
    const int row = results.add_row(std::to_string(number + 1) + ": line " + std::to_string(change.line + 1) + ", " +
                                    original + " to " + change.text);
    const int failed = first_failure(program, names, tests);
    const int last = failed < 0 ? verdict - 1 : failed;
    for (int k = 0; k <= last; k++) {  // a run stops at the first failing test
      results.set_text(row, k, k == failed ? "fail" : "pass");
    }
    if (failed >= 0) {
      killed++;
      results.set_text(row, verdict, "dead");
      results.mark(row, verdict, "done");
    } else {
      results.set_text(row, verdict, "live");
      results.mark(row, verdict, "rejected");
    }
    cell = original;  // and put the code back
    code.set_text(change.line, change.column, original);
    code.mark(change.line, change.column, "idle");
    t.set("killed", std::to_string(killed) + " of " + std::to_string(number + 1));
  }
  return {killed, static_cast<int>(changes.size())};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Killed");
  t.legend("rejected", "Survived");
  t.legend("pivot", "Mutated");
  Program program;
  for (const Json& line : input["program"].as_array()) {
    std::vector<std::string> cells;
    for (const Json& cell : line.as_array()) cells.push_back(cell.as_string());
    program.push_back(cells);
  }
  std::vector<std::string> names;
  for (const Json& name : input["inputs"].as_array()) names.push_back(name.as_string());
  std::vector<Test> tests;
  for (const Json& test : input["tests"].as_array()) {
    tests.push_back({test["args"].as_int_vector(), static_cast<int>(test["expect"].as_int())});
  }
  std::vector<std::string> rows;
  for (std::size_t at = 0; at < program.size(); at++) rows.push_back(std::to_string(at + 1));
  TracedGrid code = t.table("program", rows, {"result", "left", "op", "right", "else"});
  for (int at = 0; at < static_cast<int>(program.size()); at++) {
    const std::vector<std::string>& line = program[static_cast<std::size_t>(at)];
    for (int column = 0; column < static_cast<int>(line.size()); column++) {
      code.set_text(at, column, line[static_cast<std::size_t>(column)]);
    }
  }
  std::vector<std::string> labels;
  for (const Test& test : tests) {
    std::string label = "f(";
    for (std::size_t i = 0; i < test.args.size(); i++) {
      if (i > 0) label += ", ";
      label += std::to_string(test.args[i]);
    }
    labels.push_back(label + ") = " + std::to_string(test.expect));
  }
  std::vector<std::string> columns = labels;
  columns.push_back("verdict");
  TracedGrid results = t.table("mutants", std::vector<std::string>{}, columns);
  const int failed = first_failure(program, names, tests);
  if (failed >= 0) {
    t.note("The unchanged program fails test " + std::to_string(failed + 1) + " (" +
           labels[static_cast<std::size_t>(failed)] + "): the suite must pass before mutants mean anything");
    return;
  }
  t.note("The unchanged program passes all " + std::to_string(tests.size()) +
         " tests. Now change it, one small thing at a time");
  const auto [killed, total] = mutation_score(program, names, tests, code, results, t);
  if (total == 0) {
    t.note("There is nothing to mutate in this program");
  } else if (killed == total) {
    t.note("All " + std::to_string(total) +
           " mutants are killed: every small change to the code makes some test fail");
  } else {
    const int alive = total - killed;
    t.note("Mutation score " + std::to_string(killed) + " of " + std::to_string(total) + ": " +
           std::to_string(alive) + " " + (alive == 1 ? "mutant survives" : "mutants survive") +
           ", so the tests would not notice " + (alive == 1 ? "that change" : "those changes") + " to the code");
  }
}

ALGOVIZ_TOPIC("agents/mutation-testing", run)

}  // namespace
