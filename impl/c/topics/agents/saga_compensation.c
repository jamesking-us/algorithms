// Saga with compensation: an action made of steps in separate systems that share no transaction. Every
// step has a compensating action that undoes it. When a step fails, the steps already done are undone in
// reverse order. A compensation can fail too, or succeed with its reply lost, so it is retried and must
// be safe to run twice. A step with no compensation cannot be taken back, which is why such a step
// belongs at the end. The systems are stand-ins: a step sets a flag, its compensation clears it, and a
// script says which calls fail.
#include <string.h>

#include "algoviz/topic.h"

enum { STATE = 0, EFFECT = 1, TRIES = 2 };  // the columns of the saga's table
enum { RESULT = 0 };                        // the column of the log

typedef struct {
  const char *name;
  const char *undo;         // the name of its compensation, "" if it has none
  const char **undo_fails;  // the first attempts of the compensation: "error" or "lost"
  int undo_fail_count;
} Step;

typedef struct {
  const char *outcome;  // "completed", "compensated" or "inconsistent"
  int *effect;          // for every step, whether its effect is in the world (1) or not (0)
} Ended;

// Run the steps in order; step `fail_at` fails (-1: none does). On a failure, compensate the steps done
// so far, last first. A scripted "error" fails before doing anything; "lost" undoes the step but loses
// the reply.
static Ended run_saga(AvGrid *saga, AvGrid *log, AvTracer *t, const Step *steps, int n, int fail_at, int max_tries) {
  int *effect = AV_NEW(int, n > 0 ? n : 1);
  int done = 0;
  for (int s = 0; s < n; s++) {
    const int row = av_grid_add_row(log, steps[s].name);
    if (s == fail_at) {
      av_grid_set_text(log, row, RESULT, "fail");
      av_grid_mark(log, row, RESULT, "rejected");
      av_grid_set_text(saga, s, STATE, "fail");
      av_grid_mark(saga, s, STATE, "rejected");
      break;
    }
    effect[s] = 1;
    done++;
    av_grid_set_text(log, row, RESULT, "ok");
    av_grid_set_text(saga, s, STATE, "done");
    av_grid_mark(saga, s, STATE, "done");
    av_grid_set(saga, s, EFFECT, 1);
  }
  if (done == n) return (Ended){"completed", effect};
  av_notef(t,
           "\"%s\" failed: there is no transaction to roll back, so the %d %s already done must be undone one by one, "
           "last first",
           steps[fail_at].name, done, done == 1 ? "step" : "steps");
  bool clean = true;
  for (int s = done - 1; s >= 0; s--) {
    const Step *step = &steps[s];
    if (step->undo[0] == '\0') {
      clean = false;
      av_grid_set_text(saga, s, STATE, "kept");
      av_grid_mark(saga, s, STATE, "target");
      av_notef(t, "\"%s\" has no compensation: its effect stays although the saga is being undone", step->name);
      continue;
    }
    int tries = 0;
    bool undone = false;
    while (!undone && tries < max_tries) {
      tries++;
      av_grid_set(saga, s, TRIES, tries);
      const int row = av_grid_add_row(log, av_format("undo: %s", step->undo));
      const char *fate = tries <= step->undo_fail_count ? step->undo_fails[tries - 1] : "ok";
      if (strcmp(fate, "error") == 0) {  // the compensation did nothing
        av_grid_set_text(log, row, RESULT, "fail");
        av_grid_mark(log, row, RESULT, "rejected");
        continue;
      }
      if (effect[s] == 1) {
        effect[s] = 0;
        av_grid_set(saga, s, EFFECT, 0);
      }
      if (strcmp(fate, "lost") == 0) {  // the step is undone, but the saga was not told
        av_grid_set_text(log, row, RESULT, "lost");
        av_grid_mark(log, row, RESULT, "frontier");
        av_notef(t,
                 "\"%s\" worked but its reply was lost. The saga cannot tell, so it runs the compensation again: "
                 "undoing what is already undone must count as success",
                 step->undo);
        continue;
      }
      undone = true;
      av_grid_set_text(log, row, RESULT, "ok");
      av_grid_set_text(saga, s, STATE, "undo");
      av_grid_mark(saga, s, STATE, "visited");
    }
    if (!undone) {
      clean = false;
      av_grid_set_text(saga, s, STATE, "help");
      av_grid_mark(saga, s, STATE, "rejected");
      av_notef(t, "\"%s\" did not succeed in %d tries: the saga stops retrying and a person must finish the clean-up",
               step->undo, max_tries);
    }
  }
  return (Ended){clean ? "compensated" : "inconsistent", effect};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Done");
  av_legend(t, "rejected", "Failed");
  av_legend(t, "visited", "Compensated");
  av_legend(t, "frontier", "Reply lost");
  av_legend(t, "target", "Cannot be undone");
  const AvJson *items = av_get(input, "steps");
  const int n = av_len(items);
  Step *steps = AV_NEW(Step, n > 0 ? n : 1);
  const char **names = AV_NEW(const char *, n > 0 ? n : 1);
  for (int s = 0; s < n; s++) {
    const AvJson *item = av_at(items, s);
    steps[s].name = av_get_str(item, "name");
    steps[s].undo = av_get_str(item, "undo");
    steps[s].undo_fails = av_as_strs(av_get(item, "undo_fails"));
    steps[s].undo_fail_count = av_len(av_get(item, "undo_fails"));
    names[s] = steps[s].name;
  }
  static const char *const saga_columns[] = {"state", "effect", "undo tries"};
  AvGrid *saga = av_table(t, "saga", names, n, saga_columns, 3);
  static const char *const no_rows[1] = {NULL};
  static const char *const log_columns[] = {"result"};
  AvGrid *log = av_table(t, "log", no_rows, 0, log_columns, 1);
  const Ended ended = run_saga(saga, log, t, steps, n, (int)av_get_int(input, "fail_at"),
                               (int)av_get_int(input, "max_tries"));
  if (strcmp(ended.outcome, "completed") == 0) {
    av_notef(t, "All %d steps succeeded: the saga is complete and nothing had to be undone", n);
  } else if (strcmp(ended.outcome, "compensated") == 0) {
    av_note(t, "Every completed step has been compensated: the systems are back where they started");
  } else {
    const char *left = "";
    for (int s = 0; s < n; s++) {
      if (ended.effect[s] != 1) continue;
      if (left[0] != '\0') left = av_format("%s, ", left);
      left = av_format("%s%s", left, names[s]);
    }
    av_notef(t, "The saga failed and its clean-up is not finished. Still in effect: %s",
             left[0] == '\0' ? "nothing, but the saga could not confirm it" : left);
  }
}

ALGOVIZ_TOPIC("agents/saga-compensation", run);
