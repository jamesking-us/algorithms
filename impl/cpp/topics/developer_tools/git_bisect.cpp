// Bisecting a commit history: a test passed on an old commit and fails on the newest one, so some commit
// in between broke it. Binary search finds it: test the commit in the middle of the range still in doubt,
// and whichever way it goes, half of the range is settled. Commits that cannot be tested are skipped, and
// the answer is then a range. The test is a stand-in: a rule that fails from the breaking commit on.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int VERDICT = 0;  // the rows of the history: what the test said, and which test it was
constexpr int ORDER = 1;

bool contains(const std::vector<int>& commits, int commit) {
  return std::find(commits.begin(), commits.end(), commit) != commits.end();
}

// Stand-in for checking out a commit and running the test: "pass", "fail", or "skip" when the commit
// does not build. On a commit listed as flaky the test gives the wrong verdict.
std::string run_test(int commit, int first_bad, const std::vector<int>& untestable, const std::vector<int>& flaky) {
  if (contains(untestable, commit)) return "skip";
  bool broken = commit >= first_bad;
  if (contains(flaky, commit)) broken = !broken;
  return broken ? "fail" : "pass";
}

// The commit to test next: the one nearest the middle of the range that has not been skipped, or -1
// if every commit strictly between `good` and `bad` has been.
int pick(int good, int bad, const std::vector<bool>& skipped) {
  const int middle = (good + bad) / 2;
  for (int step = 0; step < bad - good; step++) {
    for (const int commit : {middle - step, middle + step}) {
      if (good < commit && commit < bad && !skipped[static_cast<std::size_t>(commit)]) return commit;
    }
  }
  return -1;
}

struct Outcome {
  int good;  // the first bad commit is one of good + 1 .. bad
  int bad;
  int tests;  // how many tests were run
};

// Search between commit 0, known to be good, and the last commit, known to be bad.
Outcome bisect(TracedGrid& history, int commits, int first_bad, const std::vector<int>& untestable,
               const std::vector<int>& flaky, Tracer& t) {
  int good = 0;
  int bad = commits - 1;
  std::vector<bool> skipped(static_cast<std::size_t>(commits), false);
  int tests = 0;
  history.set_text(VERDICT, good, "pass");
  history.mark(VERDICT, good, "done");
  history.set_text(VERDICT, bad, "fail");
  history.mark(VERDICT, bad, "path");
  t.set("in doubt", bad - good);
  while (true) {
    const int commit = pick(good, bad, skipped);
    if (commit == -1) break;
    history.mark(VERDICT, commit, "active");
    const std::string verdict = run_test(commit, first_bad, untestable, flaky);
    tests++;
    t.set("tests run", tests);
    history.set(ORDER, commit, tests);
    history.set_text(VERDICT, commit, verdict);
    if (verdict == "skip") {
      skipped[static_cast<std::size_t>(commit)] = true;
      history.mark(VERDICT, commit, "visited");
    } else if (verdict == "pass") {  // everything up to here is good
      for (int c = good + 1; c <= commit; c++) history.mark(VERDICT, c, "done");
      good = commit;
    } else {  // everything from here on is bad
      for (int c = commit; c < bad; c++) history.mark(VERDICT, c, "path");
      bad = commit;
    }
    t.set("in doubt", bad - good);
  }
  return {good, bad, tests};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Good");
  t.legend("path", "Bad");
  t.legend("active", "Being tested");
  t.legend("visited", "Cannot be tested");
  t.legend("target", "First bad commit");
  t.legend("pivot", "The commit that really broke it");
  const int commits = static_cast<int>(input["commits"].as_int());
  const int first_bad = static_cast<int>(input["first_bad"].as_int());
  std::vector<std::string> labels;
  for (int c = 0; c < commits; c++) labels.push_back("c" + std::to_string(c + 1));
  TracedGrid history = t.table("history", {"verdict", "test number"}, labels);
  const Outcome found =
      bisect(history, commits, first_bad, input["untestable"].as_int_vector(), input["flaky"].as_int_vector(), t);
  const int good = found.good;
  const int bad = found.bad;
  for (int c = good + 1; c <= bad; c++) history.mark(VERDICT, c, "target");
  if (bad - good > 1) {
    t.note("The first bad commit is one of c" + std::to_string(good + 2) + " to c" + std::to_string(bad + 1) +
           ". The others in that range cannot be tested, so " + std::to_string(found.tests) +
           " tests narrow the search to " + std::to_string(bad - good) + " commits and no further");
  } else if (bad == first_bad) {
    t.note("c" + std::to_string(bad + 1) + " is the first bad commit, found with " + std::to_string(found.tests) +
           " tests. Testing the commits one at a time from c2 would have taken " + std::to_string(first_bad));
  } else {
    history.mark(VERDICT, first_bad, "pivot");
    t.note("The search reports c" + std::to_string(bad + 1) + ", but the change that broke the test is in c" +
           std::to_string(first_bad + 1) +
           ". One wrong verdict threw away the half that held it, and no later test looks there again");
  }
}

ALGOVIZ_TOPIC("developer-tools/git-bisect", run)

}  // namespace
