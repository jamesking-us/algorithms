// Bisecting a commit history: a test passed on an old commit and fails on the newest one, so some commit
// in between broke it. Binary search finds it: test the commit in the middle of the range still in doubt,
// and whichever way it goes, half of the range is settled. Commits that cannot be tested are skipped, and
// the answer is then a range. The test is a stand-in: a rule that fails from the breaking commit on.
#include "algoviz/topic.h"

enum { VERDICT = 0 };  // the rows of the history: what the test said, and which test it was
enum { ORDER = 1 };

static bool contains(const int *commits, int n, int commit) {
  for (int k = 0; k < n; k++) {
    if (commits[k] == commit) {
      return true;
    }
  }
  return false;
}

typedef struct {
  const int *items;
  int len;
} IntList;

// Stand-in for checking out a commit and running the test: "pass", "fail", or "skip" when the commit
// does not build. On a commit listed as flaky the test gives the wrong verdict.
static const char *run_test(int commit, int first_bad, IntList untestable, IntList flaky) {
  if (contains(untestable.items, untestable.len, commit)) {
    return "skip";
  }
  bool broken = commit >= first_bad;
  if (contains(flaky.items, flaky.len, commit)) {
    broken = !broken;
  }
  return broken ? "fail" : "pass";
}

// The commit to test next: the one nearest the middle of the range that has not been skipped, or -1
// if every commit strictly between `good` and `bad` has been.
static int pick(int good, int bad, const bool *skipped) {
  const int middle = (good + bad) / 2;
  for (int step = 0; step < bad - good; step++) {
    const int candidates[] = {middle - step, middle + step};
    for (int k = 0; k < 2; k++) {
      const int commit = candidates[k];
      if (good < commit && commit < bad && !skipped[commit]) {
        return commit;
      }
    }
  }
  return -1;
}

typedef struct {
  int good;  // the first bad commit is one of good + 1 .. bad
  int bad;
  int tests;  // how many tests were run
} Outcome;

// Search between commit 0, known to be good, and the last commit, known to be bad.
static Outcome bisect(AvGrid *history, int commits, int first_bad, IntList untestable, IntList flaky, AvTracer *t) {
  int good = 0;
  int bad = commits - 1;
  bool *skipped = AV_NEW(bool, commits);
  int tests = 0;
  av_grid_set_text(history, VERDICT, good, "pass");
  av_grid_mark(history, VERDICT, good, "done");
  av_grid_set_text(history, VERDICT, bad, "fail");
  av_grid_mark(history, VERDICT, bad, "path");
  av_set(t, "in doubt", av_int(bad - good));
  for (;;) {
    const int commit = pick(good, bad, skipped);
    if (commit == -1) {
      break;
    }
    av_grid_mark(history, VERDICT, commit, "active");
    const char *verdict = run_test(commit, first_bad, untestable, flaky);
    tests++;
    av_set(t, "tests run", av_int(tests));
    av_grid_set(history, ORDER, commit, tests);
    av_grid_set_text(history, VERDICT, commit, verdict);
    if (strcmp(verdict, "skip") == 0) {
      skipped[commit] = true;
      av_grid_mark(history, VERDICT, commit, "visited");
    } else if (strcmp(verdict, "pass") == 0) {  // everything up to here is good
      for (int c = good + 1; c <= commit; c++) {
        av_grid_mark(history, VERDICT, c, "done");
      }
      good = commit;
    } else {  // everything from here on is bad
      for (int c = commit; c < bad; c++) {
        av_grid_mark(history, VERDICT, c, "path");
      }
      bad = commit;
    }
    av_set(t, "in doubt", av_int(bad - good));
  }
  return (Outcome){good, bad, tests};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Good");
  av_legend(t, "path", "Bad");
  av_legend(t, "active", "Being tested");
  av_legend(t, "visited", "Cannot be tested");
  av_legend(t, "target", "First bad commit");
  av_legend(t, "pivot", "The commit that really broke it");
  const int commits = (int)av_get_int(input, "commits");
  const int first_bad = (int)av_get_int(input, "first_bad");
  const char **labels = AV_NEW(const char *, commits + 1);
  for (int c = 0; c < commits; c++) {
    labels[c] = av_format("c%d", c + 1);
  }
  const char *rows[] = {"verdict", "test number"};
  AvGrid *history = av_table(t, "history", rows, 2, labels, commits);
  const AvJson *untestable = av_get(input, "untestable");
  const AvJson *flaky = av_get(input, "flaky");
  const Outcome found = bisect(history, commits, first_bad, (IntList){av_as_ints(untestable), av_len(untestable)},
                               (IntList){av_as_ints(flaky), av_len(flaky)}, t);
  const int good = found.good;
  const int bad = found.bad;
  for (int c = good + 1; c <= bad; c++) {
    av_grid_mark(history, VERDICT, c, "target");
  }
  if (bad - good > 1) {
    av_notef(t,
             "The first bad commit is one of c%d to c%d. The others in that range cannot be tested, so %d tests narrow "
             "the search to %d commits and no further",
             good + 2, bad + 1, found.tests, bad - good);
  } else if (bad == first_bad) {
    av_notef(t, "c%d is the first bad commit, found with %d tests. Testing the commits one at a time from c2 would have taken %d",
             bad + 1, found.tests, first_bad);
  } else {
    av_grid_mark(history, VERDICT, first_bad, "pivot");
    av_notef(t,
             "The search reports c%d, but the change that broke the test is in c%d. One wrong verdict threw away the "
             "half that held it, and no later test looks there again",
             bad + 1, first_bad + 1);
  }
}

ALGOVIZ_TOPIC("developer-tools/git-bisect", run);
