// Coverage-guided fuzzing: feed a program inputs made by small random changes to earlier inputs, and
// watch which branches each run reaches. An input that reaches a branch no earlier input reached is kept
// in the corpus and mutated further, so the fuzzer climbs through nested checks one at a time instead of
// having to guess them all at once. The target is a stand-in for a parser: a chain of checks on the bytes
// of its input, with a bug behind the last one.
#include <cstdint>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int SHOWN = 5;  // how many runs are shown in full before the trace skips to the ones that find something

// One check of the program under test: the bytes from `at` on must equal `text`.
struct Check {
  int at;
  std::string text;
};

// The program under test. Each check compares some bytes of the input with a constant and is only
// reached if the one before it passed. Return how many passed; all of them means the bug.
int checks_passed(const std::string& data, const std::vector<Check>& checks) {
  int passed = 0;
  for (const Check& check : checks) {
    if (data.compare(static_cast<std::size_t>(check.at), check.text.size(), check.text) != 0) break;
    passed++;
  }
  return passed;
}

// Change the input in one place: one byte to a random value or, if there is a dictionary, half of the
// time a whole dictionary word written over the bytes at a random position.
void mutate(TracedText& trial, const std::string& alphabet, const std::vector<std::string>& dictionary, Prng& prng) {
  int at = 0;
  if (!dictionary.empty() && prng.next_int(2) == 1) {
    const std::string& word = dictionary[static_cast<std::size_t>(prng.next_int(static_cast<int>(dictionary.size())))];
    const int length = static_cast<int>(word.size());
    at = prng.next_int(trial.size() - length + 1);
    trial.splice(at, length, word);
  } else {
    at = prng.next_int(trial.size());
    const char value = alphabet[static_cast<std::size_t>(prng.next_int(static_cast<int>(alphabet.size())))];
    trial.set(at, value);
  }
  trial.mark(at, "active");
}

// Add an input to the table of the corpus: its bytes, with those that pass a check marked, and the run
// that made it.
void show_in_corpus(TracedGrid& kept, const std::string& data, const std::vector<Check>& checks, int execution,
                    int passed) {
  const int size = static_cast<int>(data.size());
  const int row = kept.add_row(std::to_string(kept.rows() + 1));
  for (int i = 0; i < size; i++) kept.set_text(row, i, std::string(1, data[static_cast<std::size_t>(i)]));
  kept.set(row, size, execution);
  for (int k = 0; k < passed; k++) {
    const Check& check = checks[static_cast<std::size_t>(k)];
    for (int i = check.at; i < check.at + static_cast<int>(check.text.size()); i++) kept.mark(row, i, "done");
  }
}

struct Outcome {
  int runs;  // how many runs were made
  int deepest;  // the deepest check passed
  std::vector<std::string> corpus;
};

// Run the program on up to `budget` mutated inputs, stopping at the bug. Without guidance the corpus
// never grows.
Outcome fuzz(const std::string& first, const std::vector<Check>& checks, const std::string& alphabet,
             const std::vector<std::string>& dictionary, bool guided, int budget, Prng& prng, TracedText& trial,
             TracedGrid& coverage, TracedGrid& kept, Tracer& t) {
  const int size = static_cast<int>(first.size());
  const int bug = static_cast<int>(checks.size());
  std::vector<std::string> corpus = {first};
  int deepest = checks_passed(first, checks);
  show_in_corpus(kept, first, checks, 0, deepest);
  for (int branch = 0; branch <= deepest; branch++) {
    coverage.set(0, branch, 0);
    coverage.mark(0, branch, "done");
  }
  for (int execution = 1; execution <= budget; execution++) {
    if (deepest == bug) return {execution - 1, deepest, corpus};
    const bool skipping = execution > SHOWN;
    if (execution == SHOWN + 1) {
      t.note("Most runs reach nothing new and are thrown away. From here on only the runs that reach a "
             "new branch are shown");
    }
    if (skipping) t.pause();
    const std::string parent = corpus[static_cast<std::size_t>(prng.next_int(static_cast<int>(corpus.size())))];
    trial.splice(0, size, parent);
    mutate(trial, alphabet, dictionary, prng);
    const std::string child = trial.str();
    const int passed = checks_passed(child, checks);
    t.set("checks this run passed", passed);
    if (passed > deepest) {  // this run reached a branch that no run before it did
      if (skipping) {
        t.resume();
        trial.splice(0, size, child);  // show what the skipped steps arrived at
        t.set("checks this run passed", passed);
      }
      t.set("runs", execution);
      for (int branch = deepest + 1; branch <= passed; branch++) {
        coverage.set(0, branch, execution);
        coverage.mark(0, branch, "done");
      }
      deepest = passed;
      if (guided) {
        corpus.push_back(child);
        show_in_corpus(kept, child, checks, execution, passed);
      }
    }
    t.resume();
  }
  t.set("runs", budget);
  return {budget, deepest, corpus};
}

// A check as a column heading: "[0]=c" for one byte, "[1..3]=afe" for several.
std::string describe(const Check& check) {
  if (check.text.size() == 1) return "[" + std::to_string(check.at) + "]=" + check.text;
  return "[" + std::to_string(check.at) + ".." + std::to_string(check.at + static_cast<int>(check.text.size()) - 1) +
         "]=" + check.text;
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Check passed");
  t.legend("active", "Mutated");
  const std::string first = input["first_input"].as_string();
  std::vector<Check> checks;
  for (const Json& check : input["checks"].as_array()) {
    checks.push_back({static_cast<int>(check["at"].as_int()), check["text"].as_string()});
  }
  std::vector<std::string> dictionary;
  for (const Json& word : input["dictionary"].as_array()) dictionary.push_back(word.as_string());
  const bool guided = input["guided"].as_bool();
  const int budget = static_cast<int>(input["budget"].as_int());
  TracedText trial = t.text("input", first);
  std::vector<std::string> branches = {"start"};
  for (const Check& check : checks) branches.push_back(describe(check));
  TracedGrid coverage = t.table("coverage", {"first reached by run"}, branches);
  std::vector<std::string> columns;
  for (std::size_t i = 0; i < first.size(); i++) columns.push_back("byte " + std::to_string(i));
  columns.push_back("made by run");
  TracedGrid kept = t.table("corpus", {}, columns);
  Prng prng(static_cast<std::uint64_t>(input["seed"].as_int()));
  const Outcome found =
      fuzz(first, checks, input["alphabet"].as_string(), dictionary, guided, budget, prng, trial, coverage, kept, t);
  const int deepest = found.deepest;
  if (deepest == static_cast<int>(checks.size())) {
    t.note("Run " + std::to_string(found.runs) + " passes every check and reaches the bug. The corpus holds " +
           std::to_string(found.corpus.size()) + " input" + (found.corpus.size() > 1 ? "s" : ""));
  } else if (!guided) {
    t.note(std::to_string(budget) + " runs, and check " + std::to_string(deepest + 1) +
           " never passed. Without coverage feedback every run starts again from the first input, so a byte that "
           "was right is never kept");
  } else if (checks[static_cast<std::size_t>(deepest)].text.size() > 1) {
    t.note(std::to_string(budget) + " runs, and check " + std::to_string(deepest + 1) + " never passed. It compares " +
           std::to_string(checks[static_cast<std::size_t>(deepest)].text.size()) +
           " bytes at once: getting one of them right reaches no new branch, so nothing is kept to build on");
  } else {
    t.note("The budget of " + std::to_string(budget) + " runs is spent before check " + std::to_string(deepest + 1) +
           " passed");
  }
}

ALGOVIZ_TOPIC("developer-tools/coverage-guided-fuzzing", run)

}  // namespace
