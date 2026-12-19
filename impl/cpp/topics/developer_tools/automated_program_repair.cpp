// Automated program repair by generate and validate: run the tests and record which lines each one
// executes, rank the lines by how much more often they run in failing tests than in passing ones, then try
// small changes at the most suspicious lines (another operator, a constant moved by one) and keep the first
// changed program that passes every test.
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The columns of the program table.
constexpr int WHEN = 0;
constexpr int RESULT = 1;
constexpr int LEFT = 2;
constexpr int OP = 3;
constexpr int RIGHT = 4;

using Line = std::vector<std::string>;

struct Test {
  std::vector<int> args;
  int expect;
};

struct Run {
  int last;
  std::vector<bool> ran;
};

struct Patch {
  int line;  // -1 when no patch was found
  int column;
  std::string text;
};

// The near relatives of an operator: what a slip of the hand might have typed instead.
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

// Run the program on one input. Each line is [when, result, left, op, right]: it sets `result` to
// `left op right`, but only if `when` is empty, names a variable that is not 0, or is "!" and a
// variable that is 0. Returns the last value assigned and, for every line, whether it ran.
Run execute(const std::vector<Line>& program, const std::vector<std::string>& names, const std::vector<int>& args) {
  std::map<std::string, int> values;
  for (std::size_t k = 0; k < names.size(); k++) {
    values[names[k]] = args[k];
  }
  auto value = [&values](const std::string& text) {
    if (is_number(text)) {
      return std::stoi(text);
    }
    const auto found = values.find(text);
    return found == values.end() ? 0 : found->second;
  };
  Run run{0, {}};
  for (const Line& line : program) {
    const std::string& when = line[WHEN];
    if (!when.empty() && (when[0] == '!' ? value(when.substr(1)) != 0 : value(when) == 0)) {
      run.ran.push_back(false);
      continue;
    }
    run.ran.push_back(true);
    const int left = value(line[LEFT]);
    const int right = value(line[RIGHT]);
    const std::string& op = line[OP];
    if (op == "+") {
      run.last = left + right;
    } else if (op == "-") {
      run.last = left - right;
    } else if (op == "*") {
      run.last = left * right;
    } else if (op == "<") {
      run.last = left < right ? 1 : 0;
    } else if (op == "<=") {
      run.last = left <= right ? 1 : 0;
    } else if (op == ">") {
      run.last = left > right ? 1 : 0;
    } else if (op == ">=") {
      run.last = left >= right ? 1 : 0;
    } else if (op == "==") {
      run.last = left == right ? 1 : 0;
    } else {
      run.last = left != right ? 1 : 0;
    }
    values[line[RESULT]] = run.last;
  }
  return run;
}

// The Tarantula score of a line, in percent: the share of the failing tests that run it, against
// that share plus the share of the passing tests that run it. 0 if no failing test runs the line.
int suspiciousness(int failed_here, int failed, int passed_here, int passed) {
  if (failed_here == 0) {
    return 0;
  }
  if (passed_here == 0) {
    return 100;
  }
  return (100 * failed_here * passed) / (failed_here * passed + passed_here * failed);
}

// Every small change to try on one line, as (column, new text): the operator replaced by each of
// its near relatives, then each constant moved up and down by one.
std::vector<std::pair<int, std::string>> patches_at(const Line& line) {
  std::vector<std::pair<int, std::string>> changes;
  for (const std::string& other : swaps(line[OP])) {
    changes.emplace_back(OP, other);
  }
  for (int column : {LEFT, RIGHT}) {
    const std::string& text = line[static_cast<std::size_t>(column)];
    if (is_number(text)) {
      changes.emplace_back(column, std::to_string(std::stoi(text) + 1));
      changes.emplace_back(column, std::to_string(std::stoi(text) - 1));
    }
  }
  return changes;
}

// The number of the first test the program fails, or -1 if it passes them all.
int first_failure(const std::vector<Line>& program, const std::vector<std::string>& names, const std::vector<Test>& tests) {
  for (std::size_t k = 0; k < tests.size(); k++) {
    if (execute(program, names, tests[k].args).last != tests[k].expect) {
      return static_cast<int>(k);
    }
  }
  return -1;
}

// Run every test, record the lines it executes, and score each line. Returns the scores.
std::vector<int> localise(const std::vector<Line>& program, const std::vector<std::string>& names,
                          const std::vector<Test>& tests, TracedGrid& spectrum) {
  const int lines = static_cast<int>(program.size());
  const int count = static_cast<int>(tests.size());
  int failed = 0;
  std::vector<int> failed_here(program.size(), 0);
  std::vector<int> passed_here(program.size(), 0);
  for (int k = 0; k < count; k++) {
    const Test& test = tests[static_cast<std::size_t>(k)];
    const Run run = execute(program, names, test.args);
    const bool fails = run.last != test.expect;
    failed += fails ? 1 : 0;
    spectrum.set_text(0, k, fails ? "fail" : "pass");
    spectrum.mark(0, k, fails ? "target" : "done");
    for (int at = 0; at < lines; at++) {
      if (run.ran[static_cast<std::size_t>(at)]) {
        spectrum.set_text(at + 1, k, "ran");
        if (fails) {
          failed_here[static_cast<std::size_t>(at)]++;
        } else {
          passed_here[static_cast<std::size_t>(at)]++;
        }
      }
    }
  }
  std::vector<int> scores;
  for (int at = 0; at < lines; at++) {
    scores.push_back(suspiciousness(failed_here[static_cast<std::size_t>(at)], failed,
                                    passed_here[static_cast<std::size_t>(at)], count - failed));
    spectrum.set(at + 1, count, scores.back());
  }
  return scores;
}

// The lines some failing test runs, most suspicious first; equal scores keep the order of the program.
std::vector<int> by_suspicion(const std::vector<int>& scores) {
  std::vector<int> order;
  for (std::size_t at = 0; at < scores.size(); at++) {
    if (scores[at] > 0) {
      order.push_back(static_cast<int>(at));
    }
  }
  for (std::size_t i = 1; i < order.size(); i++) {  // insertion sort: stable, and the list is short
    std::size_t j = i;
    while (j > 0 && scores[static_cast<std::size_t>(order[j - 1])] < scores[static_cast<std::size_t>(order[j])]) {
      std::swap(order[j - 1], order[j]);
      j--;
    }
  }
  return order;
}

// Try the changes line by line in order of suspicion; validate each by running the tests. The first
// change that passes them all is left in the program and returned.
Patch repair(std::vector<Line>& program, const std::vector<std::string>& names, const std::vector<Test>& tests,
             const std::vector<int>& scores, TracedGrid& code, TracedGrid& spectrum, TracedGrid& tried, Tracer& t) {
  const int count = static_cast<int>(tests.size());
  int attempts = 0;
  for (int at : by_suspicion(scores)) {
    Line& line = program[static_cast<std::size_t>(at)];
    spectrum.mark(at + 1, count, "pivot");
    for (const auto& [column, text] : patches_at(line)) {
      const std::string original = line[static_cast<std::size_t>(column)];
      line[static_cast<std::size_t>(column)] = text;  // make the candidate
      code.set_text(at, column, text);
      code.mark(at, column, "pivot");
      attempts++;
      const int row = tried.add_row(std::to_string(attempts) + ": line " + std::to_string(at + 1) + ", " + original +
                                    " to " + text);
      const int failed = first_failure(program, names, tests);
      const int last = failed < 0 ? count - 1 : failed;
      for (int k = 0; k <= last; k++) {  // a run stops at the first failing test
        tried.set_text(row, k, k == failed ? "fail" : "pass");
      }
      t.set("candidates", attempts);
      if (failed < 0) {
        tried.set_text(row, count, "keep");
        tried.mark(row, count, "path");
        code.mark(at, column, "path");
        return Patch{at, column, text};
      }
      tried.set_text(row, count, "drop");
      line[static_cast<std::size_t>(column)] = original;  // and put the code back
      code.set_text(at, column, original);
      code.mark(at, column, "idle");
    }
    spectrum.mark(at + 1, count, "visited");
  }
  return Patch{-1, 0, ""};
}

std::string test_label(const Test& test) {
  std::string text = "f(";
  for (std::size_t k = 0; k < test.args.size(); k++) {
    text += (k > 0 ? ", " : "") + std::to_string(test.args[k]);
  }
  return text + ") = " + std::to_string(test.expect);
}

std::vector<Test> tests_of(const Json& list) {
  std::vector<Test> tests;
  for (const Json& item : list.as_array()) {
    Test test;
    for (const Json& arg : item["args"].as_array()) {
      test.args.push_back(static_cast<int>(arg.as_int()));
    }
    test.expect = static_cast<int>(item["expect"].as_int());
    tests.push_back(test);
  }
  return tests;
}

void run(const Json& input, Tracer& t) {
  t.legend("target", "Failing");
  t.legend("done", "Passing");
  t.legend("pivot", "Being changed");
  t.legend("visited", "No fix here");
  t.legend("path", "Patch");
  std::vector<Line> program;
  for (const Json& row : input["program"].as_array()) {
    Line line;
    for (const Json& text : row.as_array()) {
      line.push_back(text.as_string());
    }
    program.push_back(line);
  }
  const std::vector<Line> given = program;
  std::vector<std::string> names;
  for (const Json& name : input["inputs"].as_array()) {
    names.push_back(name.as_string());
  }
  const std::vector<Test> tests = tests_of(input["tests"]);
  const std::vector<Test> held_out = tests_of(input["held_out"]);
  std::vector<std::string> lines;
  for (std::size_t at = 0; at < program.size(); at++) {
    lines.push_back("line " + std::to_string(at + 1));
  }
  TracedGrid code = t.table("program", lines, {"when", "result", "left", "op", "right"});
  for (std::size_t at = 0; at < program.size(); at++) {
    for (std::size_t column = 0; column < program[at].size(); column++) {
      if (!program[at][column].empty()) {
        code.set_text(static_cast<int>(at), static_cast<int>(column), program[at][column]);
      }
    }
  }
  std::vector<std::string> labels;
  for (const Test& test : tests) {
    labels.push_back(test_label(test));
  }
  std::vector<std::string> rows{"verdict"};
  rows.insert(rows.end(), lines.begin(), lines.end());
  std::vector<std::string> columns = labels;
  columns.push_back("suspicion");
  TracedGrid spectrum = t.table("spectrum", rows, columns);
  const std::vector<int> scores = localise(program, names, tests, spectrum);
  if (first_failure(program, names, tests) < 0) {
    t.note("The program passes all " + std::to_string(tests.size()) + " tests: there is nothing to repair");
    return;
  }
  t.note("Lines that failing tests run and passing tests do not are the most suspicious. Try small changes there first");
  columns.back() = "verdict";
  TracedGrid tried = t.table("patches", std::vector<std::string>{}, columns);
  const Patch patch = repair(program, names, tests, scores, code, spectrum, tried, t);
  if (patch.line < 0) {
    t.note("No single small change passes every test: the fix is outside what this search can try");
    return;
  }
  t.note("Line " + std::to_string(patch.line + 1) + " with " +
         given[static_cast<std::size_t>(patch.line)][static_cast<std::size_t>(patch.column)] + " changed to " + patch.text +
         " passes all " + std::to_string(tests.size()) + " tests");
  for (const Test& test : held_out) {
    const int result = execute(program, names, test.args).last;
    if (result != test.expect) {
      t.note("But on a test that was held back, " + test_label(test) + ", the patched program gives " +
             std::to_string(result) + ": the patch fits the tests, not the intent");
      return;
    }
  }
  if (!held_out.empty()) {
    const std::size_t count = held_out.size();
    t.note("It also passes the " + std::to_string(count) + (count == 1 ? " test that was" : " tests that were") +
           " held back");
  }
}

ALGOVIZ_TOPIC("developer-tools/automated-program-repair", run)

}  // namespace
