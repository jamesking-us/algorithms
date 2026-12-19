// Reflexion: an agent attempts a task, an evaluator names what went wrong, a short lesson about it is
// written to a memory, and the next attempt is made with the lessons in front of it. Blind retries make
// the same attempts with no memory. The loop, the memory and its limit are the real mechanism; the agent
// is a stand-in that falls into each pitfall of the task with a given chance unless a lesson forbids it,
// and the evaluator is code that reports the first step that went wrong.
#include <string.h>

#include "algoviz/topic.h"

enum { RIGHT = 0, WRONG = 1 };  // the two ways to do a step
enum { NO_LESSON = -1 };

// The lessons kept between attempts, oldest first. A lesson says which way of doing one step to avoid.
// A new lesson about a step replaces the old one, and when there are more than `capacity` lessons (0
// for no limit) the oldest is dropped.
typedef struct {
  int capacity;
  AvInts steps;  // the step each lesson is about
  AvInts avoid;  // the way it says to avoid
  AvInts rows;   // where each lesson is shown
} Memory;

static Memory memory_make(int capacity) { return (Memory){capacity, {0}, {0}, {0}}; }

static int memory_size(const Memory *m) { return m->steps.len; }

// Which way the memory says to avoid at this step, or NO_LESSON.
static int lesson_for(const Memory *m, int step) {
  for (int k = 0; k < m->steps.len; k++) {
    if (m->steps.items[k] == step) return m->avoid.items[k];
  }
  return NO_LESSON;
}

static void forget(Memory *m, int k) {
  av_remove(&m->steps, k);
  av_remove(&m->avoid, k);
  av_remove(&m->rows, k);
}

// Add a lesson. Return the rows of the lessons that had to go to make room for it.
static AvInts learn(Memory *m, int step, int avoid, int row) {
  AvInts dropped = {0};
  for (int k = 0; k < m->steps.len; k++) {
    if (m->steps.items[k] == step) {
      av_push(&dropped, m->rows.items[k]);
      forget(m, k);
      break;
    }
  }
  av_push(&m->steps, step);
  av_push(&m->avoid, avoid);
  av_push(&m->rows, row);
  if (m->capacity > 0 && memory_size(m) > m->capacity) {
    av_push(&dropped, m->rows.items[0]);
    forget(m, 0);
  }
  return dropped;
}

// The stand-in for the agent: at every step it takes the wrong way with the step's chance, unless a
// lesson rules one of the two ways out, in which case it takes the other.
static int *scripted_attempt(const int *pulls, int steps, const Memory *memory, AvPrng *prng) {
  int *choices = AV_NEW(int, steps > 0 ? steps : 1);
  for (int step = 0; step < steps; step++) {
    const bool tempted = av_prng_next_int(prng, 100) < pulls[step];
    const int lesson = memory == NULL ? NO_LESSON : lesson_for(memory, step);
    if (lesson == WRONG) {
      choices[step] = RIGHT;
    } else if (lesson == RIGHT) {
      choices[step] = WRONG;
    } else {
      choices[step] = tempted ? WRONG : RIGHT;
    }
  }
  return choices;
}

typedef struct {
  int step;   // the step blamed, or -1 for a pass
  int avoid;  // the way to avoid there
} Verdict;

// The evaluator: the first step done the wrong way, and the way to avoid there. With `error` percent
// chance it blames a step that was done right instead.
static Verdict evaluate(const int *choices, int steps, int error, AvPrng *prng) {
  int first = -1;
  for (int step = 0; step < steps; step++) {
    if (choices[step] == WRONG) {
      first = step;
      break;
    }
  }
  if (first < 0) return (Verdict){-1, RIGHT};
  if (error > 0 && av_prng_next_int(prng, 100) < error) {
    AvInts innocent = {0};
    for (int step = 0; step < steps; step++) {
      if (choices[step] == RIGHT) av_push(&innocent, step);
    }
    if (innocent.len > 0) {
      const int pick = av_prng_next_int(prng, innocent.len);
      return (Verdict){innocent.items[pick], RIGHT};
    }
  }
  return (Verdict){first, WRONG};
}

// One run of the loop, untraced. Return the attempt that passed, or 0 if none did.
static int episode(const int *pulls, int steps, bool with_lessons, int capacity, int error, int max_attempts,
                   AvPrng *prng) {
  Memory memory = memory_make(capacity);
  for (int attempt = 1; attempt <= max_attempts; attempt++) {
    const int *choices = scripted_attempt(pulls, steps, with_lessons ? &memory : NULL, prng);
    const Verdict v = evaluate(choices, steps, error, prng);
    if (v.step < 0) return attempt;
    if (with_lessons) learn(&memory, v.step, v.avoid, 0);
  }
  return 0;
}

static const char *lesson_text(const char **names, const char **pitfalls, int step, int avoid) {
  if (avoid == WRONG) return av_format("%s: avoid \"%s\"", names[step], pitfalls[step]);
  return av_format("%s: do it another way", names[step]);
}

// The same loop as `episode`, shown attempt by attempt.
static int show_episode(const char **names, const char **pitfalls, const int *pulls, int steps, bool with_lessons,
                        int capacity, int error, int max_attempts, AvPrng *prng, AvTracer *t) {
  static const char *const no_rows[1] = {NULL};
  AvGrid *attempts = av_table(t, "attempts", no_rows, 0, names, steps);
  AvGrid *lessons = NULL;
  static const char *const lesson_columns[] = {"attempt"};
  if (with_lessons) lessons = av_table(t, "lessons", no_rows, 0, lesson_columns, 1);
  Memory memory = memory_make(capacity);
  for (int attempt = 1; attempt <= max_attempts; attempt++) {
    av_set(t, "attempt", av_int(attempt));
    const int *choices = scripted_attempt(pulls, steps, with_lessons ? &memory : NULL, prng);
    const int row = av_grid_add_row(attempts, av_format("attempt %d", attempt));
    for (int step = 0; step < steps; step++) {
      const bool right = choices[step] == RIGHT;
      av_grid_set_text(attempts, row, step, right ? "ok" : "bad");
      av_grid_mark(attempts, row, step, right ? "done" : "target");
    }
    const Verdict v = evaluate(choices, steps, error, prng);
    if (v.step < 0) {
      av_notef(t, "Attempt %d passes: every step is done the right way", attempt);
      return attempt;
    }
    av_grid_mark(attempts, row, v.step, "pivot");
    if (lessons == NULL) continue;
    const int lesson_row = av_grid_add_row(lessons, lesson_text(names, pitfalls, v.step, v.avoid));
    av_grid_set(lessons, lesson_row, 0, attempt);
    if (v.avoid == RIGHT) {
      av_grid_mark(lessons, lesson_row, 0, "path");
      av_notef(t,
               "The evaluator blames \"%s\", which was done right. The lesson it leaves will push the next attempts "
               "into the pitfall there",
               names[v.step]);
    }
    const AvInts dropped = learn(&memory, v.step, v.avoid, lesson_row);
    for (int k = 0; k < dropped.len; k++) av_grid_mark(lessons, dropped.items[k], 0, "frontier");
    av_set(t, "lessons in memory", av_int(memory_size(&memory)));
  }
  av_notef(t, "None of the %d attempts passes", max_attempts);
  return 0;
}

typedef struct {
  int lessons;  // episodes the loop with lessons solved in the end
  int blind;
} Solved;

// Run many episodes both ways, each pair from the same random draws, and chart the share solved
// within 1, 2, ... attempts.
static Solved compare(const int *pulls, int steps, int capacity, int error, int max_attempts, int episodes,
                      AvPrng *prng, AvPlot *chart) {
  // solved_lessons[k]: episodes that passed on attempt k
  int *solved_lessons = AV_NEW(int, max_attempts + 1);
  int *solved_blind = AV_NEW(int, max_attempts + 1);
  for (int e = 0; e < episodes; e++) {
    const int seed = av_prng_next_int(prng, 1000000000);
    AvPrng first = av_prng((uint64_t)seed);
    solved_lessons[episode(pulls, steps, true, capacity, error, max_attempts, &first)]++;
    AvPrng second = av_prng((uint64_t)seed);
    solved_blind[episode(pulls, steps, false, capacity, error, max_attempts, &second)]++;
  }
  int within_lessons = 0;
  int within_blind = 0;
  for (int k = 1; k <= max_attempts; k++) {
    within_lessons += solved_lessons[k];
    within_blind += solved_blind[k];
    av_plot_add(chart, "with lessons", k, 100.0 * within_lessons / episodes);
    av_plot_add(chart, "blind retries", k, 100.0 * within_blind / episodes);
  }
  return (Solved){within_lessons, within_blind};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Done right");
  av_legend(t, "target", "Pitfall");
  av_legend(t, "pivot", "Blamed by the evaluator");
  av_legend(t, "path", "Wrong lesson");
  av_legend(t, "frontier", "No longer in memory");
  const AvJson *steps_json = av_get(input, "steps");
  const int steps = av_len(steps_json);
  const char **names = AV_NEW(const char *, steps > 0 ? steps : 1);
  const char **pitfalls = AV_NEW(const char *, steps > 0 ? steps : 1);
  int *pulls = AV_NEW(int, steps > 0 ? steps : 1);
  for (int i = 0; i < steps; i++) {
    const AvJson *step = av_at(steps_json, i);
    names[i] = av_get_str(step, "name");
    pitfalls[i] = av_get_str(step, "pitfall");
    pulls[i] = (int)av_get_int(step, "pull");
  }
  const bool with_lessons = strcmp(av_get_str(input, "mode"), "lessons") == 0;
  const int capacity = (int)av_get_int(input, "capacity");
  const int error = (int)av_get_int(input, "evaluator_error");
  const int max_attempts = (int)av_get_int(input, "max_attempts");
  const int episodes = (int)av_get_int(input, "episodes");
  AvPrng shown = av_prng((uint64_t)av_get_int(input, "seed"));
  show_episode(names, pitfalls, pulls, steps, with_lessons, capacity, error, max_attempts, &shown, t);
  static const char *const series[] = {"with lessons", "blind retries"};
  AvPlot *chart = av_plot(t, "solved within this many attempts", series, 2, "attempts", "percent of episodes");
  AvPrng many = av_prng((uint64_t)av_get_int(input, "seed"));
  const Solved solved = compare(pulls, steps, capacity, error, max_attempts, episodes, &many, chart);
  av_set(t, "solved with lessons", av_str(av_format("%d of %d", solved.lessons, episodes)));
  av_set(t, "solved by blind retries", av_str(av_format("%d of %d", solved.blind, episodes)));
  av_notef(t,
           "Over %d episodes of up to %d attempts, the loop with lessons solves %d and blind retries solve %d. Each "
           "pair of episodes starts from the same random draws",
           episodes, max_attempts, solved.lessons, solved.blind);
}

ALGOVIZ_TOPIC("agents/reflexion", run);
