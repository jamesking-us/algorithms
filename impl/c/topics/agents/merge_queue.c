// Merge queue: branches written side by side by different agents are merged into main one at a time.
// The queue takes the branch at its head, rebases it on the current main (a conflict if it changes a
// line that main changed after the branch was cut), runs the tests on the rebased result, and merges
// it or sends it back. The agents and the test suite are stand-ins: a branch is a list of line ranges,
// and its test outcome is given by the input.
#include "algoviz/topic.h"

enum { BASE = 0, TRIES = 1, STATE = 2 };  // the columns of the branches table

// One range of lines a branch changes, lines counted from 1.
typedef struct {
  int file;
  int lo;
  int hi;
} Change;

typedef AV_VEC(Change) Changes;

typedef struct {
  const int *order;      // the branches in the order they were merged
  int merged_count;
  const char **state;    // the final state of every branch: "main" or "out"
} Outcome;

// Process the queue until it is empty. Branches are numbered from 1; changes[b - 1] lists what branch
// b changes. tests[b - 1] is "pass" or "fail" for the branch on its own, and breaks_with[b - 1] names
// a branch whose presence on main makes this branch's tests fail the first time (0 for none). A branch
// that is sent back returns to the end of the queue once if `resubmit` is set.
static Outcome merge_queue(AvGrid *main_lines, AvGrid *board, AvQueue *queue, AvList *merged, AvTracer *t,
                           const char *const *files, const Changes *changes, int n, const char *const *tests,
                           const int *breaks_with, bool resubmit) {
  int version = 0;                     // the number of merges main has had
  int *merged_at = AV_NEW(int, n + 1);  // the version of main each branch made, 0 while it is not merged
  int *base = AV_NEW(int, n + 1);       // the version of main each branch was cut from
  int *tries = AV_NEW(int, n + 1);
  const char **state = AV_NEW(const char *, n);
  for (int b = 0; b < n; b++) state[b] = "wait";
  int runs = 0;
  av_set(t, "main version", av_int(version));
  for (int b = 1; b <= n; b++) {
    av_queue_push(queue, b);
    av_grid_set(board, b - 1, BASE, 0);
    av_grid_set_text(board, b - 1, STATE, "wait");
  }
  while (!av_queue_empty(queue)) {
    const int b = av_queue_pop(queue);
    tries[b]++;
    av_grid_set(board, b - 1, TRIES, tries[b]);
    av_grid_mark(board, b - 1, STATE, "active");
    // Rebase on main: every line the branch changes must be as it was when the branch was cut.
    int clash = 0;
    const Changes *branch = &changes[b - 1];
    for (int c = 0; c < branch->len; c++) {
      const Change *change = &branch->items[c];
      int line = change->lo;
      while (line <= change->hi && clash == 0) {
        const int owner = av_grid_get(main_lines, change->file, line - 1);
        if (owner != 0 && merged_at[owner] > base[b]) {
          clash = owner;
          av_notef(t, "Merge conflict: B%d changes line %d of %s, which B%d changed on main after B%d was cut", b, line,
                   files[change->file], owner, b);
        }
        line++;
      }
      if (clash != 0) break;
    }
    bool passed = false;
    if (clash == 0) {  // the quality gate: the tests run on the branch as rebased, not as written
      runs++;
      av_set(t, "test runs", av_int(runs));
      const int other = breaks_with[b - 1];
      if (strcmp(tests[b - 1], "pass") != 0) {
        av_notef(t, "The tests of B%d fail", b);
      } else if (other != 0 && merged_at[other] > 0 && tries[b] == 1) {
        av_notef(t, "B%d passed its tests on its own, but on top of B%d they fail: only testing the rebased result shows it",
                 b, other);
      } else {
        passed = true;
      }
    }
    if (passed) {
      version++;
      merged_at[b] = version;
      for (int c = 0; c < branch->len; c++) {
        const Change *change = &branch->items[c];
        for (int line = change->lo; line <= change->hi; line++) av_grid_set(main_lines, change->file, line - 1, b);
      }
      av_list_append(merged, b);
      av_set(t, "main version", av_int(version));
      state[b - 1] = "main";
      av_grid_set_text(board, b - 1, STATE, "main");
      av_grid_mark(board, b - 1, STATE, "done");
    } else if (resubmit && tries[b] == 1) {  // back to its agent, which redoes the work on today's main
      base[b] = version;
      av_grid_set(board, b - 1, BASE, version);
      av_grid_set_text(board, b - 1, STATE, "back");
      av_grid_mark(board, b - 1, STATE, "frontier");
      av_queue_push(queue, b);
    } else {
      state[b - 1] = "out";
      av_grid_set_text(board, b - 1, STATE, "out");
      av_grid_mark(board, b - 1, STATE, "rejected");
    }
  }
  return (Outcome){av_list_values(merged), av_list_size(merged), state};
}

// A branch and what it changes, as a row heading: "B2: api.py 4-7".
static const char *describe(int b, const Changes *changes, const char *const *files) {
  const char *text = av_format("B%d: ", b);
  for (int i = 0; i < changes->len; i++) {
    text = av_format("%s%s%s %d-%d", text, i > 0 ? ", " : "", files[changes->items[i].file], changes->items[i].lo,
                     changes->items[i].hi);
  }
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "At the head of the queue");
  av_legend(t, "done", "Merged");
  av_legend(t, "frontier", "Sent back");
  av_legend(t, "rejected", "Dropped");
  const AvJson *file_list = av_get(input, "files");
  const int file_count = av_len(file_list);
  const char **files = av_as_strs(file_list);
  const AvJson *branches = av_get(input, "branches");
  const int n = av_len(branches);
  Changes *changes = AV_NEW(Changes, n);
  const char **tests = AV_NEW(const char *, n);
  int *breaks_with = AV_NEW(int, n);
  const char **headings = AV_NEW(const char *, n);
  for (int b = 0; b < n; b++) {
    const AvJson *branch = av_at(branches, b);
    const AvJson *list = av_get(branch, "changes");
    for (int c = 0; c < av_len(list); c++) {
      const AvJson *change = av_at(list, c);
      av_push(&changes[b], (Change){(int)av_at_int(change, 0), (int)av_at_int(change, 1), (int)av_at_int(change, 2)});
    }
    headings[b] = describe(b + 1, &changes[b], files);
    tests[b] = av_get_str(branch, "tests");
    breaks_with[b] = (int)av_get_int(branch, "breaks_with");
  }
  const int lines = (int)av_get_int(input, "lines");
  const char **numbers = AV_NEW(const char *, lines);
  for (int line = 1; line <= lines; line++) numbers[line - 1] = av_format("%d", line);
  AvGrid *main_lines = av_table(t, "main", files, file_count, numbers, lines);
  static const char *const columns[] = {"base", "tries", "state"};
  AvGrid *board = av_table(t, "branches", headings, n, columns, 3);
  AvQueue *queue = av_queue(t, "queue", NULL);
  AvList *merged = av_list(t, "merged", NULL);
  const Outcome outcome = merge_queue(main_lines, board, queue, merged, t, files, changes, n, tests, breaks_with,
                                      av_get_bool(input, "resubmit"));
  int turns = 0;
  for (int b = 0; b < n; b++) turns += av_grid_value(board, b, TRIES);
  av_notef(t, "%d of %d branches are on main, after %d turns at the head of the queue", outcome.merged_count, n, turns);
}

ALGOVIZ_TOPIC("agents/merge-queue", run);
