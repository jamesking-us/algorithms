// Merge queue: branches written side by side by different agents are merged into main one at a time.
// The queue takes the branch at its head, rebases it on the current main (a conflict if it changes a
// line that main changed after the branch was cut), runs the tests on the rebased result, and merges
// it or sends it back. The agents and the test suite are stand-ins: a branch is a list of line ranges,
// and its test outcome is given by the input.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int BASE = 0, TRIES = 1, STATE = 2;  // the columns of the branches table

// One range of lines a branch changes, lines counted from 1.
struct Change {
  int file;
  int lo;
  int hi;
};

struct Outcome {
  std::vector<int> order;          // the branches in the order they were merged
  std::vector<std::string> state;  // the final state of every branch: "main" or "out"
};

// Process the queue until it is empty. Branches are numbered from 1; changes[b - 1] lists what branch
// b changes. tests[b - 1] is "pass" or "fail" for the branch on its own, and breaks_with[b - 1] names
// a branch whose presence on main makes this branch's tests fail the first time (0 for none). A branch
// that is sent back returns to the end of the queue once if `resubmit` is set.
Outcome merge_queue(TracedGrid& main, TracedGrid& board, TracedQueue& queue, TracedList& merged, Tracer& t,
                    const std::vector<std::string>& files, const std::vector<std::vector<Change>>& changes,
                    const std::vector<std::string>& tests, const std::vector<int>& breaks_with, bool resubmit) {
  const int n = static_cast<int>(changes.size());
  int version = 0;                    // the number of merges main has had
  std::vector<int> merged_at(n + 1, 0);  // the version of main each branch made, 0 while it is not merged
  std::vector<int> base(n + 1, 0);       // the version of main each branch was cut from
  std::vector<int> tries(n + 1, 0);
  std::vector<std::string> state(n, "wait");
  int runs = 0;
  t.set("main version", version);
  for (int b = 1; b <= n; b++) {
    queue.push(b);
    board.set(b - 1, BASE, 0);
    board.set_text(b - 1, STATE, "wait");
  }
  while (!queue.empty()) {
    const int b = queue.pop();
    tries[b]++;
    board.set(b - 1, TRIES, tries[b]);
    board.mark(b - 1, STATE, "active");
    // Rebase on main: every line the branch changes must be as it was when the branch was cut.
    int clash = 0;
    for (const Change& change : changes[b - 1]) {
      int line = change.lo;
      while (line <= change.hi && clash == 0) {
        const int owner = main.get(change.file, line - 1);
        if (owner != 0 && merged_at[owner] > base[b]) {
          clash = owner;
          t.note("Merge conflict: B" + std::to_string(b) + " changes line " + std::to_string(line) + " of " +
                 files[change.file] + ", which B" + std::to_string(owner) + " changed on main after B" +
                 std::to_string(b) + " was cut");
        }
        line++;
      }
      if (clash != 0) break;
    }
    bool passed = false;
    if (clash == 0) {  // the quality gate: the tests run on the branch as rebased, not as written
      runs++;
      t.set("test runs", runs);
      const int other = breaks_with[b - 1];
      if (tests[b - 1] != "pass") {
        t.note("The tests of B" + std::to_string(b) + " fail");
      } else if (other != 0 && merged_at[other] > 0 && tries[b] == 1) {
        t.note("B" + std::to_string(b) + " passed its tests on its own, but on top of B" + std::to_string(other) +
               " they fail: only testing the rebased result shows it");
      } else {
        passed = true;
      }
    }
    if (passed) {
      version++;
      merged_at[b] = version;
      for (const Change& change : changes[b - 1]) {
        for (int line = change.lo; line <= change.hi; line++) main.set(change.file, line - 1, b);
      }
      merged.append(b);
      t.set("main version", version);
      state[b - 1] = "main";
      board.set_text(b - 1, STATE, "main");
      board.mark(b - 1, STATE, "done");
    } else if (resubmit && tries[b] == 1) {  // back to its agent, which redoes the work on today's main
      base[b] = version;
      board.set(b - 1, BASE, version);
      board.set_text(b - 1, STATE, "back");
      board.mark(b - 1, STATE, "frontier");
      queue.push(b);
    } else {
      state[b - 1] = "out";
      board.set_text(b - 1, STATE, "out");
      board.mark(b - 1, STATE, "rejected");
    }
  }
  return {merged.to_vector(), state};
}

// A branch and what it changes, as a row heading: "B2: api.py 4-7".
std::string describe(int b, const std::vector<Change>& changes, const std::vector<std::string>& files) {
  std::string text = "B" + std::to_string(b) + ": ";
  for (std::size_t i = 0; i < changes.size(); i++) {
    if (i > 0) text += ", ";
    text += files[changes[i].file] + " " + std::to_string(changes[i].lo) + "-" + std::to_string(changes[i].hi);
  }
  return text;
}

void run(const Json& input, Tracer& t) {
  t.legend("active", "At the head of the queue");
  t.legend("done", "Merged");
  t.legend("frontier", "Sent back");
  t.legend("rejected", "Dropped");
  std::vector<std::string> files;
  for (const Json& file : input["files"].as_array()) files.push_back(file.as_string());
  std::vector<std::vector<Change>> changes;
  std::vector<std::string> tests;
  std::vector<int> breaks_with;
  std::vector<std::string> headings;
  for (const Json& branch : input["branches"].as_array()) {
    std::vector<Change> ranges;
    for (const Json& change : branch["changes"].as_array()) {
      ranges.push_back({static_cast<int>(change[0].as_int()), static_cast<int>(change[1].as_int()),
                        static_cast<int>(change[2].as_int())});
    }
    headings.push_back(describe(static_cast<int>(changes.size()) + 1, ranges, files));
    changes.push_back(ranges);
    tests.push_back(branch["tests"].as_string());
    breaks_with.push_back(static_cast<int>(branch["breaks_with"].as_int()));
  }
  const int n = static_cast<int>(changes.size());
  std::vector<std::string> numbers;
  for (int line = 1; line <= input["lines"].as_int(); line++) numbers.push_back(std::to_string(line));
  TracedGrid main = t.table("main", files, numbers);
  TracedGrid board = t.table("branches", headings, {"base", "tries", "state"});
  TracedQueue queue = t.queue("queue");
  TracedList merged = t.list("merged");
  const Outcome outcome =
      merge_queue(main, board, queue, merged, t, files, changes, tests, breaks_with, input["resubmit"].as_bool());
  int turns = 0;
  for (int b = 0; b < n; b++) turns += board.value(b, TRIES);
  t.note(std::to_string(outcome.order.size()) + " of " + std::to_string(n) + " branches are on main, after " +
         std::to_string(turns) + " turns at the head of the queue");
}

ALGOVIZ_TOPIC("agents/merge-queue", run)

}  // namespace
