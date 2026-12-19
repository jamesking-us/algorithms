// Durable execution: a workflow writes the result of every step to a log before it moves on. When the
// process crashes and starts again, the workflow runs from the top, but a step whose result is in the
// log is not run again: its logged result is used, so its side effect happens once. Beside it, the
// same workflow with no log, which repeats everything after a crash. The steps are stand-ins: each
// only counts how often it really ran, and returns a number that differs from run to run.
#include "algoviz/topic.h"

enum { RUNS = 0, RESULT = 1, UNDONE = 2 };  // the columns of a workflow's table
enum { LOGGED = 0 };                        // the column of the log

typedef struct {
  int step;
  const char *phase;  // "before" the step really runs, or "after" its side effect but before its log record
} Crash;

typedef struct {
  int *runs;     // how often each step really ran
  int *undone;   // how often it was undone
  int *results;  // the results of the last run
} Outcome;

static bool crash_at(const Crash *crashes, int crash_count, int next_crash, int s, const char *phase) {
  return next_crash < crash_count && crashes[next_crash].step == s && strcmp(crashes[next_crash].phase, phase) == 0;
}

// Run the steps in order until all are done, restarting from the top after every crash. With a log, a
// step that is in it is replayed, not run. `crashes` lists the crash points in the order they strike.
// With a log, once step rewind_after is first logged the workflow is rewound to the checkpoint after
// the first rewind_to steps (-1 for no rewind).
static Outcome run_workflow(AvTracer *t, const char *const *names, int n, AvGrid *table, AvGrid *log,
                            const Crash *crashes, int crash_count, int rewind_after, int rewind_to) {
  int *runs = AV_NEW(int, n);
  int *undone = AV_NEW(int, n);
  int *results = AV_NEW(int, n);
  int entries = 0;  // steps whose results are in the log
  int next_crash = 0;
  bool rewound = false;
  int starts = 0;
  while (true) {
    starts++;
    av_set(t, "process starts", av_int(starts));
    bool crashed = false;
    int s = 0;
    while (s < n && !crashed) {
      if (log != NULL && s < entries) {  // replay: take the logged result, do nothing
        results[s] = av_grid_get(log, s, LOGGED);
        av_grid_set(table, s, RESULT, results[s]);
        av_grid_mark(table, s, RESULT, "visited");
        s++;
        continue;
      }
      if (crash_at(crashes, crash_count, next_crash, s, "before")) {
        next_crash++;
        crashed = true;
        continue;
      }
      runs[s]++;  // the side effect happens in the world
      av_grid_set(table, s, RUNS, runs[s]);
      if (runs[s] - undone[s] > 1) av_grid_mark(table, s, RUNS, "rejected");
      results[s] = 100 * (s + 1) + runs[s];
      av_grid_set(table, s, RESULT, results[s]);
      if (crash_at(crashes, crash_count, next_crash, s, "after")) {
        next_crash++;
        crashed = true;
        continue;
      }
      if (log != NULL) {  // the checkpoint: the result is safe before the next step starts
        if (entries == av_grid_rows(log)) av_grid_add_row(log, names[s]);
        av_grid_set(log, entries, LOGGED, results[s]);
        av_grid_mark(log, entries, LOGGED, "done");
        entries++;
        if (s == rewind_after && !rewound) {
          rewound = true;
          av_notef(t,
                   "Rewind to the checkpoint after %s: the later steps are undone, newest first, and their log records "
                   "dropped",
                   rewind_to > 0 ? names[rewind_to - 1] : "the start");
          for (int k = entries - 1; k >= rewind_to; k--) {
            undone[k]++;
            results[k] = 0;
            av_grid_set(table, k, UNDONE, undone[k]);
            av_grid_clear(table, k, RESULT);
            av_grid_clear(log, k, LOGGED);
            av_grid_mark(log, k, LOGGED, "idle");
          }
          entries = rewind_to;
          s = rewind_to;
          continue;
        }
      }
      s++;
    }
    if (!crashed) return (Outcome){runs, undone, results};
    if (log == NULL) {
      av_note(t,
              "Crash: the process dies and its memory is lost. Nothing records what was done, so the restart begins "
              "again");
    } else if (entries == 0) {
      av_note(t, "Crash: the process dies and its memory is lost. The log is empty, so the restart begins again");
    } else {
      av_notef(t, "Crash: the process dies and its memory is lost. The log survives: the restart replays %d %s from it",
               entries, entries == 1 ? "step" : "steps");
    }
    for (int k = 0; k < n; k++) {  // the results held in memory are gone
      if (results[k] != 0) {
        results[k] = 0;
        av_grid_clear(table, k, RESULT);
        av_grid_mark(table, k, RESULT, "idle");
      }
    }
  }
}

// The names of the steps whose side effect happened more than once without being undone.
static const char *repeated(const char *const *names, int n, Outcome outcome) {
  const char *found = "";
  for (int s = 0; s < n; s++) {
    if (outcome.runs[s] - outcome.undone[s] > 1) found = av_format("%s%s%s", found, found[0] == '\0' ? "" : ", ", names[s]);
  }
  return found;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Replayed from the log");
  av_legend(t, "done", "Logged");
  av_legend(t, "rejected", "Side effect repeated");
  const AvJson *steps = av_get(input, "steps");
  const int n = av_len(steps);
  const char **names = av_as_strs(steps);
  const AvJson *crash_list = av_get(input, "crashes");
  const int crash_count = av_len(crash_list);
  Crash *crashes = AV_NEW(Crash, crash_count);
  for (int c = 0; c < crash_count; c++) {
    crashes[c] = (Crash){(int)av_at_int(av_at(crash_list, c), 0), av_at_str(av_at(crash_list, c), 1)};
  }
  static const char *const plain_columns[] = {"runs", "result"};
  AvGrid *plain = av_table(t, "without log", names, n, plain_columns, 2);
  const char *twice = repeated(names, n, run_workflow(t, names, n, plain, NULL, crashes, crash_count, -1, 0));
  if (twice[0] != '\0') av_notef(t, "Without a log, the restart repeated the side effects of: %s", twice);
  const int rewind_after = (int)av_get_int(input, "rewind_after");
  static const char *const columns[] = {"runs", "result", "undone"};
  AvGrid *durable = av_table(t, "with log", names, n, columns, rewind_after >= 0 ? 3 : 2);
  static const char *const no_rows[1] = {NULL};
  static const char *const log_columns[] = {"result"};
  AvGrid *log = av_table(t, "log", no_rows, 0, log_columns, 1);
  twice = repeated(names, n,
                   run_workflow(t, names, n, durable, log, crashes, crash_count, rewind_after,
                                (int)av_get_int(input, "rewind_to")));
  if (twice[0] != '\0') {
    av_notef(t,
             "Even with the log, this ran twice: %s. The crash fell between its side effect and its log record, so the "
             "step must be safe to repeat",
             twice);
  } else if (rewind_after < 0) {
    av_note(t, "With the log, every side effect happened exactly once");
  }
}

ALGOVIZ_TOPIC("agents/durable-execution", run);
