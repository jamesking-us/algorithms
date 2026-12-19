// pass@k and pass^k: run every task of an eval several times and ask two questions of the first k
// attempts. pass@k is the share of tasks where at least one of them passed; pass^k is the share where
// all of them passed. As k grows the first can only climb and the second can only fall.
#include "algoviz/topic.h"

// A stand-in for running an agent: attempt j at task i passes with probability rates[i] percent.
// Fill the grid, one row per task, and return the outcomes, row by row.
static bool *noisy_attempts(const int *rates, int tasks, int attempts, AvPrng *prng, AvGrid *grid) {
  bool *outcomes = AV_NEW(bool, tasks * attempts);
  for (int task = 0; task < tasks; task++) {
    for (int attempt = 0; attempt < attempts; attempt++) {
      const bool passed = av_prng_next_int(prng, 100) < rates[task];
      av_grid_set(grid, task, attempt, passed ? 1 : 0);
      av_grid_mark(grid, task, attempt, passed ? "done" : "rejected");
      outcomes[task * attempts + attempt] = passed;
    }
  }
  return outcomes;
}

// For k = 1 .. the number of attempts, count the tasks with at least one pass among their first k
// attempts, and the tasks whose first k attempts all passed. Fill the two lists of counts.
static void pass_curves(AvGrid *grid, AvTracer *t, int *at_least_one, int *every_time) {
  const int tasks = av_grid_rows(grid);
  const int attempts = av_grid_cols(grid);
  const char **columns = AV_NEW(const char *, attempts);
  for (int k = 1; k <= attempts; k++) columns[k - 1] = av_format("k=%d", k);
  static const char *const names[] = {"pass@k", "pass^k"};
  AvGrid *by_k = av_table(t, "tasks counted", names, 2, columns, attempts);
  AvPlot *chart = av_plot(t, "share of tasks", names, 2, "k", "share of tasks");
  bool *any_passed = AV_NEW(bool, tasks);  // so far, over attempts 1..k
  bool *all_passed = AV_NEW(bool, tasks);
  for (int task = 0; task < tasks; task++) all_passed[task] = true;
  for (int k = 1; k <= attempts; k++) {
    av_set(t, "k", av_int(k));
    int some = 0;
    int every = 0;
    for (int task = 0; task < tasks; task++) {
      const bool passed = av_grid_get(grid, task, k - 1) == 1;
      any_passed[task] = any_passed[task] || passed;
      all_passed[task] = all_passed[task] && passed;
      if (any_passed[task]) some++;
      if (all_passed[task]) every++;
    }
    av_grid_set(by_k, 0, k - 1, some);
    av_grid_set(by_k, 1, k - 1, every);
    av_plot_add(chart, "pass@k", k, (double)some / tasks);
    av_plot_add(chart, "pass^k", k, (double)every / tasks);
    at_least_one[k - 1] = some;
    every_time[k - 1] = every;
  }
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Pass");
  av_legend(t, "rejected", "Fail");
  const int *rates = av_as_ints(av_get(input, "rates"));
  const int attempts = (int)av_get_int(input, "attempts");
  const int tasks = av_len(av_get(input, "rates"));
  const char **rows = AV_NEW(const char *, tasks);
  const char **columns = AV_NEW(const char *, attempts);
  for (int i = 0; i < tasks; i++) rows[i] = av_format("task %d", i + 1);
  for (int j = 0; j < attempts; j++) columns[j] = av_format("%d", j + 1);
  AvGrid *grid = av_table(t, "attempts", rows, tasks, columns, attempts);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  noisy_attempts(rates, tasks, attempts, &prng, grid);
  int *at_least_one = AV_NEW(int, attempts);
  int *every_time = AV_NEW(int, attempts);
  pass_curves(grid, t, at_least_one, every_time);
  av_notef(t,
           "With one attempt %d of %d tasks pass. With %d attempts, %d pass at least once (pass@%d) and %d pass every "
           "time (pass^%d)",
           at_least_one[0], tasks, attempts, at_least_one[attempts - 1], attempts, every_time[attempts - 1], attempts);
}

ALGOVIZ_TOPIC("agents/pass-at-k", run);
