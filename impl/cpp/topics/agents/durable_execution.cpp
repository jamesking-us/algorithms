// Durable execution: a workflow writes the result of every step to a log before it moves on. When the
// process crashes and starts again, the workflow runs from the top, but a step whose result is in the
// log is not run again: its logged result is used, so its side effect happens once. Beside it, the
// same workflow with no log, which repeats everything after a crash. The steps are stand-ins: each
// only counts how often it really ran, and returns a number that differs from run to run.
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

constexpr int RUNS = 0, RESULT = 1, UNDONE = 2;  // the columns of a workflow's table
constexpr int LOGGED = 0;                        // the column of the log

struct Crash {
  int step;
  std::string phase;  // "before" the step really runs, or "after" its side effect but before its log record
};

struct Outcome {
  std::vector<int> runs;     // how often each step really ran
  std::vector<int> undone;   // how often it was undone
  std::vector<int> results;  // the results of the last run
};

// Run the steps in order until all are done, restarting from the top after every crash. With a log, a
// step that is in it is replayed, not run. `crashes` lists the crash points in the order they strike.
// With a log, once step rewind_after is first logged the workflow is rewound to the checkpoint after
// the first rewind_to steps (-1 for no rewind).
Outcome run_workflow(Tracer& t, const std::vector<std::string>& names, TracedGrid& table, TracedGrid* log,
                     const std::vector<Crash>& crashes, int rewind_after, int rewind_to) {
  const int n = static_cast<int>(names.size());
  const int crash_count = static_cast<int>(crashes.size());
  std::vector<int> runs(n, 0);
  std::vector<int> undone(n, 0);
  std::vector<int> results(n, 0);
  int entries = 0;  // steps whose results are in the log
  int next_crash = 0;
  bool rewound = false;
  int starts = 0;
  while (true) {
    starts++;
    t.set("process starts", starts);
    bool crashed = false;
    int s = 0;
    while (s < n && !crashed) {
      if (log != nullptr && s < entries) {  // replay: take the logged result, do nothing
        results[s] = log->get(s, LOGGED);
        table.set(s, RESULT, results[s]);
        table.mark(s, RESULT, "visited");
        s++;
        continue;
      }
      if (next_crash < crash_count && crashes[next_crash].step == s && crashes[next_crash].phase == "before") {
        next_crash++;
        crashed = true;
        continue;
      }
      runs[s]++;  // the side effect happens in the world
      table.set(s, RUNS, runs[s]);
      if (runs[s] - undone[s] > 1) table.mark(s, RUNS, "rejected");
      results[s] = 100 * (s + 1) + runs[s];
      table.set(s, RESULT, results[s]);
      if (next_crash < crash_count && crashes[next_crash].step == s && crashes[next_crash].phase == "after") {
        next_crash++;
        crashed = true;
        continue;
      }
      if (log != nullptr) {  // the checkpoint: the result is safe before the next step starts
        if (entries == log->rows()) log->add_row(names[s]);
        log->set(entries, LOGGED, results[s]);
        log->mark(entries, LOGGED, "done");
        entries++;
        if (s == rewind_after && !rewound) {
          rewound = true;
          t.note("Rewind to the checkpoint after " + (rewind_to > 0 ? names[rewind_to - 1] : std::string("the start")) +
                 ": the later steps are undone, newest first, and their log records dropped");
          for (int k = entries - 1; k >= rewind_to; k--) {
            undone[k]++;
            results[k] = 0;
            table.set(k, UNDONE, undone[k]);
            table.clear(k, RESULT);
            log->clear(k, LOGGED);
            log->mark(k, LOGGED, "idle");
          }
          entries = rewind_to;
          s = rewind_to;
          continue;
        }
      }
      s++;
    }
    if (!crashed) return {runs, undone, results};
    if (log == nullptr) {
      t.note("Crash: the process dies and its memory is lost. Nothing records what was done, so the restart begins again");
    } else if (entries == 0) {
      t.note("Crash: the process dies and its memory is lost. The log is empty, so the restart begins again");
    } else {
      t.note("Crash: the process dies and its memory is lost. The log survives: the restart replays " +
             std::to_string(entries) + (entries == 1 ? " step" : " steps") + " from it");
    }
    for (int k = 0; k < n; k++) {  // the results held in memory are gone
      if (results[k] != 0) {
        results[k] = 0;
        table.clear(k, RESULT);
        table.mark(k, RESULT, "idle");
      }
    }
  }
}

// The names of the steps whose side effect happened more than once without being undone.
std::string repeated(const std::vector<std::string>& names, const Outcome& outcome) {
  std::string found;
  for (std::size_t s = 0; s < names.size(); s++) {
    if (outcome.runs[s] - outcome.undone[s] > 1) found += (found.empty() ? "" : ", ") + names[s];
  }
  return found;
}

void run(const Json& input, Tracer& t) {
  t.legend("visited", "Replayed from the log");
  t.legend("done", "Logged");
  t.legend("rejected", "Side effect repeated");
  std::vector<std::string> names;
  for (const Json& name : input["steps"].as_array()) names.push_back(name.as_string());
  std::vector<Crash> crashes;
  for (const Json& crash : input["crashes"].as_array()) {
    crashes.push_back({static_cast<int>(crash[0].as_int()), crash[1].as_string()});
  }
  TracedGrid plain = t.table("without log", names, {"runs", "result"});
  std::string twice = repeated(names, run_workflow(t, names, plain, nullptr, crashes, -1, 0));
  if (!twice.empty()) t.note("Without a log, the restart repeated the side effects of: " + twice);
  const int rewind_after = static_cast<int>(input["rewind_after"].as_int());
  std::vector<std::string> columns = {"runs", "result"};
  if (rewind_after >= 0) columns.push_back("undone");
  TracedGrid durable = t.table("with log", names, columns);
  TracedGrid log = t.table("log", {}, {"result"});
  twice = repeated(names, run_workflow(t, names, durable, &log, crashes, rewind_after,
                                       static_cast<int>(input["rewind_to"].as_int())));
  if (!twice.empty()) {
    t.note("Even with the log, this ran twice: " + twice +
           ". The crash fell between its side effect and its log record, so the step must be safe to repeat");
  } else if (rewind_after < 0) {
    t.note("With the log, every side effect happened exactly once");
  }
}

ALGOVIZ_TOPIC("agents/durable-execution", run)

}  // namespace
