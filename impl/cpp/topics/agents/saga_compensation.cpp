// Saga with compensation: an action made of steps in separate systems that share no transaction. Every
// step has a compensating action that undoes it. When a step fails, the steps already done are undone in
// reverse order. A compensation can fail too, or succeed with its reply lost, so it is retried and must
// be safe to run twice. A step with no compensation cannot be taken back, which is why such a step
// belongs at the end. The systems are stand-ins: a step sets a flag, its compensation clears it, and a
// script says which calls fail.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const int STATE = 0, EFFECT = 1, TRIES = 2;  // the columns of the saga's table
const int RESULT = 0;                        // the column of the log

struct Step {
  std::string name;
  std::string undo;                     // the name of its compensation, "" if it has none
  std::vector<std::string> undo_fails;  // the first attempts of the compensation: "error" or "lost"
};

struct Ended {
  std::string outcome;      // "completed", "compensated" or "inconsistent"
  std::vector<int> effect;  // for every step, whether its effect is in the world (1) or not (0)
};

// Run the steps in order; step `fail_at` fails (-1: none does). On a failure, compensate the steps done
// so far, last first. A scripted "error" fails before doing anything; "lost" undoes the step but loses
// the reply.
Ended run_saga(TracedGrid& saga, TracedGrid& log, Tracer& t, const std::vector<Step>& steps, int fail_at,
               int max_tries) {
  const int n = static_cast<int>(steps.size());
  std::vector<int> effect(steps.size(), 0);
  int done = 0;
  for (int s = 0; s < n; s++) {
    const int row = log.add_row(steps[static_cast<std::size_t>(s)].name);
    if (s == fail_at) {
      log.set_text(row, RESULT, "fail");
      log.mark(row, RESULT, "rejected");
      saga.set_text(s, STATE, "fail");
      saga.mark(s, STATE, "rejected");
      break;
    }
    effect[static_cast<std::size_t>(s)] = 1;
    done++;
    log.set_text(row, RESULT, "ok");
    saga.set_text(s, STATE, "done");
    saga.mark(s, STATE, "done");
    saga.set(s, EFFECT, 1);
  }
  if (done == n) return {"completed", effect};
  t.note("\"" + steps[static_cast<std::size_t>(fail_at)].name + "\" failed: there is no transaction to roll back, so the " +
         std::to_string(done) + (done == 1 ? " step" : " steps") +
         " already done must be undone one by one, last first");
  bool clean = true;
  for (int s = done - 1; s >= 0; s--) {
    const Step& step = steps[static_cast<std::size_t>(s)];
    if (step.undo.empty()) {
      clean = false;
      saga.set_text(s, STATE, "kept");
      saga.mark(s, STATE, "target");
      t.note("\"" + step.name + "\" has no compensation: its effect stays although the saga is being undone");
      continue;
    }
    int tries = 0;
    bool undone = false;
    while (!undone && tries < max_tries) {
      tries++;
      saga.set(s, TRIES, tries);
      const int row = log.add_row("undo: " + step.undo);
      const std::string fate =
          tries <= static_cast<int>(step.undo_fails.size()) ? step.undo_fails[static_cast<std::size_t>(tries - 1)] : "ok";
      if (fate == "error") {  // the compensation did nothing
        log.set_text(row, RESULT, "fail");
        log.mark(row, RESULT, "rejected");
        continue;
      }
      if (effect[static_cast<std::size_t>(s)] == 1) {
        effect[static_cast<std::size_t>(s)] = 0;
        saga.set(s, EFFECT, 0);
      }
      if (fate == "lost") {  // the step is undone, but the saga was not told
        log.set_text(row, RESULT, "lost");
        log.mark(row, RESULT, "frontier");
        t.note("\"" + step.undo +
               "\" worked but its reply was lost. The saga cannot tell, so it runs the compensation again: undoing "
               "what is already undone must count as success");
        continue;
      }
      undone = true;
      log.set_text(row, RESULT, "ok");
      saga.set_text(s, STATE, "undo");
      saga.mark(s, STATE, "visited");
    }
    if (!undone) {
      clean = false;
      saga.set_text(s, STATE, "help");
      saga.mark(s, STATE, "rejected");
      t.note("\"" + step.undo + "\" did not succeed in " + std::to_string(max_tries) +
             " tries: the saga stops retrying and a person must finish the clean-up");
    }
  }
  return {clean ? "compensated" : "inconsistent", effect};
}

void run(const Json& input, Tracer& t) {
  t.legend("done", "Done");
  t.legend("rejected", "Failed");
  t.legend("visited", "Compensated");
  t.legend("frontier", "Reply lost");
  t.legend("target", "Cannot be undone");
  std::vector<Step> steps;
  std::vector<std::string> names;
  for (const Json& item : input["steps"].as_array()) {
    Step step{item["name"].as_string(), item["undo"].as_string(), {}};
    for (const Json& fate : item["undo_fails"].as_array()) step.undo_fails.push_back(fate.as_string());
    names.push_back(step.name);
    steps.push_back(step);
  }
  TracedGrid saga = t.table("saga", names, {"state", "effect", "undo tries"});
  TracedGrid log = t.table("log", {}, {"result"});
  const Ended ended = run_saga(saga, log, t, steps, static_cast<int>(input["fail_at"].as_int()),
                               static_cast<int>(input["max_tries"].as_int()));
  if (ended.outcome == "completed") {
    t.note("All " + std::to_string(names.size()) + " steps succeeded: the saga is complete and nothing had to be undone");
  } else if (ended.outcome == "compensated") {
    t.note("Every completed step has been compensated: the systems are back where they started");
  } else {
    std::string left;
    for (std::size_t s = 0; s < names.size(); s++) {
      if (ended.effect[s] != 1) continue;
      if (!left.empty()) left += ", ";
      left += names[s];
    }
    t.note("The saga failed and its clean-up is not finished. Still in effect: " +
           (left.empty() ? "nothing, but the saga could not confirm it" : left));
  }
}

ALGOVIZ_TOPIC("agents/saga-compensation", run)

}  // namespace
