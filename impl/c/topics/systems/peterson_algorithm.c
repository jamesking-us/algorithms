// Peterson's algorithm: mutual exclusion for two threads from plain reads and writes. A thread
// raises its flag to say it wants to enter, then gives the turn to the other thread, and waits
// while the other's flag is up and the turn is still the other's. Whoever wrote `turn` last waits.
// The threads are interleaved one shared-memory step at a time by a schedule: a scripted prefix,
// then a seeded random choice.
#include "algoviz/topic.h"

enum { TURN = 2 };  // rows 0 and 1 of the shared table are the flags
// The steps of each thread's loop.
typedef enum { RAISE, GIVE_TURN, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER } Step;
static const char *const lines[] = {"flag[me] = 1",      "turn = other",     "while flag[other]",
                                    "and turn == other", "critical section", "flag[me] = 0"};
enum { MAX_STEPS = 200 };  // the scheduler stops here even if a thread has not finished

typedef struct {
  const Step *program;
  int length;
  int rounds;
  AvTracer *t;
  AvGrid *shared;
  AvGrid *code;
  AvPlot *chart;
  int pc[2];    // the position in the program of each thread's next step
  int done[2];  // rounds finished
  int inside;
  int most;
} Peterson;

// Peterson's order, and two broken variants: the turn given before the flag is raised, and no turn at all.
static const Step *program_of(const char *variant, int *length) {
  static const Step turn_first[] = {GIVE_TURN, RAISE, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER};
  static const Step flags_only[] = {RAISE, CHECK_FLAG, CRITICAL, LOWER};
  static const Step peterson[] = {RAISE, GIVE_TURN, CHECK_FLAG, CHECK_TURN, CRITICAL, LOWER};
  if (strcmp(variant, "turn-first") == 0) {
    *length = 6;
    return turn_first;
  }
  if (strcmp(variant, "flags-only") == 0) {
    *length = 4;
    return flags_only;
  }
  *length = 6;
  return peterson;
}

static Peterson *new_peterson(const char *variant, int rounds, AvTracer *t) {
  Peterson *p = AV_NEW(Peterson, 1);
  p->program = program_of(variant, &p->length);
  p->rounds = rounds;
  p->t = t;
  const char *shared_rows[] = {"flag[0]", "flag[1]", "turn"};
  const char *value_column[] = {"value"};
  p->shared = av_table(t, "shared", shared_rows, 3, value_column, 1);
  const char *threads[] = {"T0", "T1"};
  const char **labels = AV_NEW(const char *, p->length);
  for (int k = 0; k < p->length; k++) labels[k] = lines[p->program[k]];
  p->code = av_table(t, "program", threads, 2, labels, p->length);
  const char *series[] = {"threads inside"};
  p->chart = av_plot(t, "critical section", series, 1, "step", "threads");
  for (int row = 0; row < 3; row++) av_grid_set(p->shared, row, 0, 0);
  for (int i = 0; i < 2; i++) av_grid_mark(p->code, i, 0, "active");
  av_plot_add(p->chart, "threads inside", 0, 0);
  return p;
}

static Step at(const Peterson *p, int i) { return p->program[p->pc[i]]; }

static int position(const Peterson *p, Step step) {
  for (int k = 0; k < p->length; k++) {
    if (p->program[k] == step) return k;
  }
  return p->length;
}

static bool has(const Peterson *p, Step step) { return position(p, step) < p->length; }

// Move thread i's program counter to `step`, and show where it is.
static void go(Peterson *p, int i, Step step) {
  av_grid_mark(p->code, i, p->pc[i], "idle");
  p->pc[i] = position(p, step);
  av_grid_mark(p->code, i, p->pc[i], step == CRITICAL ? "path" : "active");
}

static Step next(const Peterson *p, int i) { return p->program[p->pc[i] + 1]; }

// Is every unfinished thread spinning on a flag that can no longer change?
static bool stuck(const Peterson *p) {
  for (int i = 0; i < 2; i++) {
    if (p->done[i] < p->rounds) {
      if (at(p, i) != CHECK_FLAG || has(p, CHECK_TURN) || av_grid_value(p->shared, 1 - i, 0) == 0) return false;
    }
  }
  return true;
}

static void enter(Peterson *p, int i, int now) {
  go(p, i, CRITICAL);
  av_plot_add(p->chart, "threads inside", now, p->inside);
  p->inside++;
  av_plot_add(p->chart, "threads inside", now, p->inside);
  if (p->most < p->inside) p->most = p->inside;
  if (p->inside > 1) av_note(p->t, "Both threads are in the critical section: mutual exclusion is broken");
}

// Thread i carries out its next step, which reads or writes one shared variable.
static void step(Peterson *p, int i, int now) {
  const int other = 1 - i;
  switch (at(p, i)) {
    case RAISE:
      av_grid_set(p->shared, i, 0, 1);
      go(p, i, next(p, i));
      break;
    case GIVE_TURN:
      av_grid_set(p->shared, TURN, 0, other);
      go(p, i, next(p, i));
      break;
    case CHECK_FLAG: {
      const int flag = av_grid_get(p->shared, other, 0);
      if (flag == 0) {
        enter(p, i, now);  // the other thread does not want in
      } else if (has(p, CHECK_TURN)) {
        go(p, i, CHECK_TURN);
      }
      // otherwise spin on the flag
      break;
    }
    case CHECK_TURN: {
      const int turn = av_grid_get(p->shared, TURN, 0);
      if (turn == other) {
        go(p, i, CHECK_FLAG);  // the other thread has the turn: keep waiting
      } else {
        enter(p, i, now);
      }
      break;
    }
    case CRITICAL:  // leave the critical section
      av_plot_add(p->chart, "threads inside", now, p->inside);
      p->inside--;
      av_plot_add(p->chart, "threads inside", now, p->inside);
      go(p, i, LOWER);
      break;
    case LOWER:
      av_grid_set(p->shared, i, 0, 0);
      p->done[i]++;
      if (p->done[i] == p->rounds) {
        av_grid_mark(p->code, i, p->pc[i], "done");
      } else {
        go(p, i, p->program[0]);
      }
      break;
  }
}

// Run the threads until both have finished their rounds. Return the most that were ever
// inside the critical section at once.
static int simulate(Peterson *p, const char *schedule, uint64_t seed) {
  AvPrng prng = av_prng(seed);
  const int scripted = (int)strlen(schedule);
  int running = -1;
  for (int now = 1; now <= MAX_STEPS; now++) {
    if (p->done[0] == p->rounds && p->done[1] == p->rounds) break;
    if (stuck(p)) {
      av_note(p->t, "Both flags are up and each thread waits for the other's to fall: they wait for ever");
      break;
    }
    int i = now <= scripted ? schedule[now - 1] - '0' : av_prng_next_int(&prng, 2);
    if (p->done[i] == p->rounds) i = 1 - i;  // a finished thread has nothing left to run
    if (i != running) {
      running = i;
      av_set(p->t, "running", av_str(av_format("T%d", i)));
    }
    step(p, i, now);
  }
  av_set(p->t, "most inside at once", av_int(p->most));
  return p->most;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Next step");
  av_legend(t, "path", "In critical section");
  av_legend(t, "done", "Finished");
  Peterson *peterson = new_peterson(av_get_str(input, "variant"), (int)av_get_int(input, "rounds"), t);
  simulate(peterson, av_get_str(input, "schedule"), (uint64_t)av_get_int(input, "seed"));
}

ALGOVIZ_TOPIC("systems/peterson-algorithm", run);
