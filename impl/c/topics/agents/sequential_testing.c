// Sequential testing: compare two systems one task at a time with Wald's sequential probability ratio
// test. Only the tasks on which the two disagree carry evidence. Each one moves the log likelihood ratio
// between "B is no better" (B wins half the disagreements) and "B is better by the stated margin" up or
// down by a fixed step, and the test stops as soon as the ratio crosses a boundary set by the two error
// rates. The second mode shows the mistake this replaces: running an ordinary fixed-size test after every
// task and stopping the first time it says "significant". The outcomes are illustrative, made by a stated
// rule from the shared Prng.
#include <string.h>

#include "algoviz/topic.h"

enum { ONLY_A = 1, ONLY_B = 2 };                      // rows of the outcomes table, between "both pass" and "both fail"
enum { BETTER = 1, NO_BETTER = -1, UNDECIDED = 0 };   // how a test ends
enum { PEEKING = 0, ONCE = 1, SEQUENTIAL = 2 };       // the rows of the table of experiments
enum { FIXED_CAP = 600 };                             // the largest fixed-size test searched for

typedef struct {
  int a;  // 1 if the first system passed the task, else 0
  int b;
} Outcome;

// Illustrative data, not measurements: the task has a difficulty from 0 to 99, and a system passes
// it when its skill, moved up or down by as much as `luck`, is above the difficulty.
static Outcome run_task(int skill_a, int skill_b, int luck, AvPrng *prng) {
  const int difficulty = av_prng_next_int(prng, 100);
  const int luck_a = av_prng_next_int(prng, 2 * luck + 1) - luck;
  const int luck_b = av_prng_next_int(prng, 2 * luck + 1) - luck;
  return (Outcome){skill_a + luck_a > difficulty ? 1 : 0, skill_b + luck_b > difficulty ? 1 : 0};
}

// The chance of k or more successes in n tries that each succeed with chance p: the sum of the
// binomial terms from n down to k, each made from the one above it.
static double upper_tail(int n, int k, double p) {
  double term = 1.0;
  for (int i = 0; i < n; i++) term *= p;  // p^n, the chance that every try succeeds
  double total = 0.0;
  for (int j = n; j >= k; j--) {
    total += term;
    term = term * j / (n - j + 1) * (1.0 - p) / p;
  }
  return total;
}

// The smallest number of disagreements at which a test planned in advance has the same two error
// rates: it calls B better when B wins at least c of n, with c the smallest count that chance alone
// reaches with probability at most alpha, and it must then catch a real margin with probability at
// least 1 - beta. Returns 0 if none up to FIXED_CAP does.
static int fixed_size(double p1, double alpha, double beta) {
  for (int n = 1; n <= FIXED_CAP; n++) {
    // Walk c down from n while the chance of c or more wins by luck stays within alpha.
    double null_term = 1.0;
    double real_term = 1.0;
    for (int i = 0; i < n; i++) {
      null_term *= 0.5;
      real_term *= p1;
    }
    double null_tail = 0.0;
    double power = 0.0;
    int c = n;
    while (c >= 0 && null_tail + null_term <= alpha) {
      null_tail += null_term;
      power += real_term;
      null_term = null_term * c / (n - c + 1);
      real_term = real_term * c / (n - c + 1) * (1.0 - p1) / p1;
      c--;
    }
    if (power >= 1.0 - beta) return n;
  }
  return 0;
}

// Wald's test between "B wins half the disagreements" and "B wins p1 of them".
typedef struct {
  double win;     // what a disagreement B wins adds to the ratio
  double loss;    // what one A wins adds: a negative number
  double accept;  // at or above this: B is better
  double reject;  // at or below this: B is no better
  double ratio;
} Sprt;

static Sprt sprt_make(double p1, double alpha, double beta) {
  return (Sprt){av_log(p1 / 0.5), av_log((1.0 - p1) / 0.5), av_log((1.0 - beta) / alpha),
                av_log(beta / (1.0 - alpha)), 0.0};
}

// Take in one task and say whether the test has ended.
static int sprt_update(Sprt *sprt, int a, int b) {
  if (b > a) {
    sprt->ratio += sprt->win;
  } else if (a > b) {
    sprt->ratio += sprt->loss;
  }
  if (sprt->ratio >= sprt->accept) return BETTER;
  if (sprt->ratio <= sprt->reject) return NO_BETTER;
  return UNDECIDED;
}

// A probability to three decimal places, written the same way in every language.
static const char *thousandths(double value) {
  const int shown = (int)(value * 1000.0 + 0.5);
  return av_format("%d.%03d", shown / 1000, shown % 1000);
}

typedef struct {
  int verdict;
  int tasks;   // tasks used
  int wins_a;  // disagreements that went to A
  int wins_b;
} Ended;

// Run tasks until the ratio crosses a boundary or the limit is reached.
static Ended sequential_test(Sprt *sprt, int limit, int skill_a, int skill_b, int luck, AvPrng *prng,
                             AvGrid *outcomes, AvPlot *chart) {
  int counts[4] = {0, 0, 0, 0};
  int verdict = UNDECIDED;
  int tasks = 0;
  while (tasks < limit && verdict == UNDECIDED) {
    const Outcome o = run_task(skill_a, skill_b, luck, prng);
    tasks++;
    const int row = 2 * (1 - o.a) + (1 - o.b);
    counts[row]++;
    av_grid_set(outcomes, row, 0, counts[row]);
    verdict = sprt_update(sprt, o.a, o.b);
    av_plot_add(chart, "evidence", tasks, sprt->ratio);
  }
  return (Ended){verdict, tasks, counts[ONLY_A], counts[ONLY_B]};
}

static void show_sequential(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "A disagreement: counts as evidence");
  const double alpha = (double)av_get_int(input, "alpha") / 100.0;
  const double beta = (double)av_get_int(input, "beta") / 100.0;
  const double p1 = (double)av_get_int(input, "margin") / 100.0;
  const int limit = (int)av_get_int(input, "limit");
  Sprt sprt = sprt_make(p1, alpha, beta);
  static const char *const rows[] = {"both pass", "only A", "only B", "both fail"};
  static const char *const columns[] = {"tasks"};
  AvGrid *outcomes = av_table(t, "outcomes", rows, 4, columns, 1);
  av_grid_mark(outcomes, ONLY_A, 0, "active");
  av_grid_mark(outcomes, ONLY_B, 0, "active");
  static const char *const series[] = {"evidence", "B is better", "B is no better"};
  AvPlot *chart = av_plot(t, "log likelihood ratio", series, 3, "task", "log likelihood ratio");
  av_plot_add(chart, "B is better", 0, sprt.accept);
  av_plot_add(chart, "B is better", limit, sprt.accept);
  av_plot_add(chart, "B is no better", 0, sprt.reject);
  av_plot_add(chart, "B is no better", limit, sprt.reject);
  av_plot_add(chart, "evidence", 0, 0.0);
  const int planned = fixed_size(p1, alpha, beta);
  av_set(t, "a fixed-size test needs (disagreements)",
         planned > 0 ? av_int(planned) : av_str(av_format("more than %d", FIXED_CAP)));
  av_note(t, "Each task only B passes moves the evidence up, each task only A passes moves it down further, and "
             "a task both pass or both fail leaves it where it is. The test stops at the first line it reaches");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Ended ended = sequential_test(&sprt, limit, (int)av_get_int(input, "skill_a"), (int)av_get_int(input, "skill_b"),
                                      (int)av_get_int(input, "luck"), &prng, outcomes, chart);
  av_set(t, "tasks used", av_int(ended.tasks));
  av_set(t, "disagreements used", av_int(ended.wins_a + ended.wins_b));
  const char *split = av_format("%d of the %d disagreements went to B", ended.wins_b, ended.wins_a + ended.wins_b);
  if (ended.verdict == BETTER) {
    av_set(t, "verdict", av_str("B is better"));
    av_notef(t, "After %d tasks %s and the evidence crosses the upper line: stop and call B better", ended.tasks, split);
  } else if (ended.verdict == NO_BETTER) {
    av_set(t, "verdict", av_str("B is no better"));
    av_notef(t, "After %d tasks %s and the evidence crosses the lower line: stop and call B no better", ended.tasks,
             split);
  } else {
    av_set(t, "verdict", av_str("undecided"));
    av_notef(t,
             "The limit of %d tasks is reached with the evidence still between the lines: %s, too close to either "
             "claim to settle it",
             limit, split);
  }
}

typedef struct {
  int stopped_at;   // the task at which a peeker stops, 0 if never
  bool once;        // one test at the end calls B better
  bool sequential;  // the sequential test does
  double p_value;   // at the end
} Experiment;

// One experiment of `limit` tasks, read three ways. With a chart, the p-value is drawn after every
// disagreement.
static Experiment one_experiment(int limit, int skill_a, int skill_b, int luck, double p1, double alpha, double beta,
                                 AvPrng *prng, AvPlot *chart) {
  Sprt sprt = sprt_make(p1, alpha, beta);
  int sequential = UNDECIDED;
  int wins_a = 0;
  int wins_b = 0;
  int stopped_at = 0;
  double p_value = 1.0;
  for (int task = 1; task <= limit; task++) {
    const Outcome o = run_task(skill_a, skill_b, luck, prng);
    if (sequential == UNDECIDED) sequential = sprt_update(&sprt, o.a, o.b);
    if (o.a == o.b) continue;
    if (o.b > o.a) {
      wins_b++;
    } else {
      wins_a++;
    }
    // The ordinary test: how often would chance alone give B this many of the disagreements?
    p_value = upper_tail(wins_a + wins_b, wins_b, 0.5);
    if (chart != NULL) av_plot_add(chart, "p-value", task, p_value);
    if (stopped_at == 0 && p_value < alpha) stopped_at = task;
  }
  return (Experiment){stopped_at, p_value < alpha, sequential == BETTER, p_value};
}

static void show_peeking(const AvJson *input, AvTracer *t) {
  const double alpha = (double)av_get_int(input, "alpha") / 100.0;
  const double beta = (double)av_get_int(input, "beta") / 100.0;
  const double p1 = (double)av_get_int(input, "margin") / 100.0;
  const int limit = (int)av_get_int(input, "limit");
  const int experiments = (int)av_get_int(input, "experiments");
  const int skill_a = (int)av_get_int(input, "skill_a");
  const int skill_b = (int)av_get_int(input, "skill_b");
  const int luck = (int)av_get_int(input, "luck");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  static const char *const first_series[] = {"p-value", "threshold"};
  AvPlot *first = av_plot(t, "p-value in experiment 1", first_series, 2, "task", "p-value");
  av_plot_add(first, "threshold", 0, alpha);
  av_plot_add(first, "threshold", limit, alpha);
  static const char *const declared_rows[] = {"peek after every task", "one test at the end", "sequential test"};
  static const char *const declared_columns[] = {"count", "percent"};
  AvGrid *declared = av_table(t, "experiments that call B better", declared_rows, 3, declared_columns, 2);
  static const char *const rate_series[] = {"peeking", "one test", "sequential"};
  AvPlot *rate = av_plot(t, "called better (percent of experiments)", rate_series, 3, "experiments", "percent");
  int counts[3] = {0, 0, 0};
  int shown[3] = {-1, -1, -1};
  const int batch = experiments / 15 > 1 ? experiments / 15 : 1;
  for (int e = 1; e <= experiments; e++) {
    const Experiment x =
        one_experiment(limit, skill_a, skill_b, luck, p1, alpha, beta, &prng, e == 1 ? first : NULL);
    if (e == 1 && x.stopped_at > 0) {
      av_notef(t,
               "Experiment 1: after task %d the p-value is below %s. Someone who checks after every task stops here "
               "and reports that B is better. Left to run, the same experiment ends with p = %s",
               x.stopped_at, thousandths(alpha), thousandths(x.p_value));
    } else if (e == 1) {
      av_notef(t,
               "Experiment 1: the p-value never drops below %s, so checking after every task changes nothing this "
               "time. It ends with p = %s",
               thousandths(alpha), thousandths(x.p_value));
    }
    if (x.stopped_at > 0) counts[PEEKING]++;
    if (x.once) counts[ONCE]++;
    if (x.sequential) counts[SEQUENTIAL]++;
    if (e == 1 || e % batch == 0 || e == experiments) {
      av_set(t, "experiments", av_int(e));
      for (int row = 0; row < 3; row++) {
        if (counts[row] != shown[row]) {
          av_grid_set(declared, row, 0, counts[row]);
          shown[row] = counts[row];
        }
      }
      av_plot_add(rate, "peeking", e, 100.0 * counts[PEEKING] / e);
      av_plot_add(rate, "one test", e, 100.0 * counts[ONCE] / e);
      av_plot_add(rate, "sequential", e, 100.0 * counts[SEQUENTIAL] / e);
    }
  }
  for (int row = 0; row < 3; row++) {
    av_grid_set(declared, row, 1, (200 * counts[row] + experiments) / (2 * experiments));
  }
  const bool same = skill_a == skill_b;
  av_notef(t,
           "Of %d experiments, checking after every task calls B better in %d, one test at the end in %d and the "
           "sequential test in %d. %s",
           experiments, counts[PEEKING], counts[ONCE], counts[SEQUENTIAL],
           same ? "The two systems are the same, so every one of those is a false alarm"
                : "The two systems really differ here, so these are not all false alarms");
}

static void run(const AvJson *input, AvTracer *t) {
  if (strcmp(av_get_str(input, "mode"), "peeking") == 0) {
    show_peeking(input, t);
  } else {
    show_sequential(input, t);
  }
}

ALGOVIZ_TOPIC("agents/sequential-testing", run);
