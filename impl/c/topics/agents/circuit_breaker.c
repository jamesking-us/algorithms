// Circuit breaker: a guard in front of a tool that may be down. While closed it lets calls through and
// counts failures in a row; at a threshold it opens, and calls fail at once without touching the tool;
// after a cool-down it goes half-open and lets a single probe through, which closes it on success and
// opens it again on failure. The tool is a stand-in: a script says in which steps it is down, and a
// failed call costs a fixed timeout.
#include "algoviz/topic.h"

typedef enum { CLOSED, OPEN, HALF_OPEN } State;
enum { TOOL = 0, BREAKER = 1, CALL = 2, FAILURES = 3 };  // the rows of the timeline

static const char *name_of(State state) { return state == CLOSED ? "closed" : state == OPEN ? "open" : "half-open"; }

// A stand-in for calling a remote tool: it fails in every step the script marks as down, and otherwise
// in `flake` percent of calls.
static bool flaky_tool(const int *health, int step, int flake, AvPrng *prng) {
  if (health[step] == 0) return false;
  if (flake > 0 && av_prng_next_int(prng, 100) < flake) return false;
  return true;
}

typedef struct {
  AvTracer *t;
  int threshold;
  int cooldown;
  State state;
  int failures;  // in a row
  int opened_at;
} Breaker;

// `threshold` failures in a row open the breaker; an open breaker waits `cooldown` steps before it
// lets a probe through.
static Breaker new_breaker(AvTracer *t, int threshold, int cooldown) {
  av_set(t, "breaker", av_str(name_of(CLOSED)));
  return (Breaker){t, threshold, cooldown, CLOSED, 0, 0};
}

static void move_to(Breaker *breaker, State state) {
  breaker->state = state;
  av_set(breaker->t, "breaker", av_str(name_of(state)));
}

// May a call go to the tool now? An open breaker turns half-open once the cool-down is over.
static bool allows(Breaker *breaker, int now) {
  if (breaker->state == OPEN && now - breaker->opened_at > breaker->cooldown) move_to(breaker, HALF_OPEN);
  return breaker->state != OPEN;
}

// Take note of how a call that reached the tool ended.
static void record(Breaker *breaker, bool succeeded, int now) {
  if (succeeded) {
    breaker->failures = 0;
    if (breaker->state == HALF_OPEN) move_to(breaker, CLOSED);
    return;
  }
  breaker->failures++;
  if (breaker->state == HALF_OPEN || breaker->failures >= breaker->threshold) {
    breaker->opened_at = now;
    move_to(breaker, OPEN);
  }
}

typedef struct {
  AvStrs outcomes;  // "ok", "fail", or "fast" for a call the breaker turned away
  int reached;      // calls that reached the tool
  int failed;       // how many of those failed
  int waited;       // time spent waiting for failures
} Calls;

// Make one call in every step, through the breaker if there is one.
static Calls call_tool(AvGrid *timeline, AvTracer *t, Breaker *breaker, const int *health, int steps, int flake,
                       int timeout, AvPrng *prng) {
  Calls calls = {{0}, 0, 0, 0};
  int failures = 0;  // in a row, for the run without a breaker
  for (int step = 0; step < steps; step++) {
    if (breaker != NULL) {
      const bool allowed = allows(breaker, step);
      const State state = breaker->state;
      av_grid_set_text(timeline, BREAKER, step, state == CLOSED ? "C" : state == OPEN ? "O" : "H");
      if (state != CLOSED) av_grid_mark(timeline, BREAKER, step, state == OPEN ? "frontier" : "active");
      if (!allowed) {
        av_push(&calls.outcomes, "fast");
        av_grid_set_text(timeline, CALL, step, "fast");
        av_grid_mark(timeline, CALL, step, "visited");
        continue;
      }
    }
    const bool succeeded = flaky_tool(health, step, flake, prng);
    calls.reached++;
    av_set(t, "calls that reached the tool", av_int(calls.reached));
    if (succeeded) {
      failures = 0;
      av_push(&calls.outcomes, "ok");
      av_grid_set_text(timeline, CALL, step, "ok");
      av_grid_mark(timeline, CALL, step, "done");
    } else {
      failures++;
      calls.failed++;
      calls.waited += timeout;
      av_push(&calls.outcomes, "fail");
      av_grid_set_text(timeline, CALL, step, "fail");
      av_grid_mark(timeline, CALL, step, "rejected");
      av_set(t, "time spent waiting", av_int(calls.waited));
    }
    if (breaker != NULL) {
      record(breaker, succeeded, step);
      failures = breaker->failures;
    }
    av_grid_set(timeline, FAILURES, step, failures);
  }
  return calls;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "target", "Tool is down");
  av_legend(t, "frontier", "Breaker open");
  av_legend(t, "active", "Half-open: one probe");
  av_legend(t, "done", "Served");
  av_legend(t, "rejected", "Failed after a timeout");
  av_legend(t, "visited", "Turned away at once");
  const int *health = av_as_ints(av_get(input, "health"));
  const int steps = av_len(av_get(input, "health"));
  const int threshold = (int)av_get_int(input, "threshold");
  const int timeout = (int)av_get_int(input, "timeout");
  const char **columns = AV_NEW(const char *, steps);
  for (int step = 0; step < steps; step++) columns[step] = av_format("%d", step);
  static const char *const rows[] = {"tool up", "breaker", "call", "failures in a row"};
  AvGrid *timeline = av_table(t, "calls", rows, 4, columns, steps);
  for (int step = 0; step < steps; step++) {
    av_grid_set(timeline, TOOL, step, health[step]);
    if (health[step] == 0) av_grid_mark(timeline, TOOL, step, "target");
  }
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  if (threshold == 0) {
    av_set(t, "calls that reached the tool", av_int(0));
    av_set(t, "time spent waiting", av_int(0));
    const Calls calls = call_tool(timeline, t, NULL, health, steps, (int)av_get_int(input, "flake"), timeout, &prng);
    av_notef(t, "With no breaker all %d calls reached the tool: %d failed, each after a timeout of %d, %d in all", steps,
             calls.failed, timeout, calls.waited);
    return;
  }
  Breaker breaker = new_breaker(t, threshold, (int)av_get_int(input, "cooldown"));
  av_set(t, "calls that reached the tool", av_int(0));
  av_set(t, "time spent waiting", av_int(0));
  const Calls calls = call_tool(timeline, t, &breaker, health, steps, (int)av_get_int(input, "flake"), timeout, &prng);
  av_notef(t,
           "The breaker turned away %d of %d calls at once. %d reached the tool and %d of those failed, costing %d in "
           "timeouts",
           steps - calls.reached, steps, calls.reached, calls.failed, calls.waited);
}

ALGOVIZ_TOPIC("agents/circuit-breaker", run);
