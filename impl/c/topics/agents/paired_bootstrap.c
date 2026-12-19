// Paired bootstrap: two systems were scored pass or fail on the same eval tasks, and one passed more.
// To see how far that difference could be an accident of which tasks were in the set, draw a new set of
// the same size from the tasks, with replacement, many times, and recompute the difference each time. The
// spread of those differences gives a confidence interval, and the share of resamples in which the first
// system is ahead says how sure the ranking is. The unpaired version draws the tasks separately for each
// system, which throws away the fact that both met the same tasks. The outcomes are illustrative, made by
// a stated rule from the shared Prng.
#include "algoviz/topic.h"

enum { BINS = 17 };              // bars of the histogram
enum { TASKS = 0, DRAWN = 1 };   // the columns of the outcomes table
enum { DETAILED = 4 };           // resamples shown one at a time

typedef struct {
  int c[4];
} Counts;

typedef struct {
  int *a;  // 1 where the first system passed the task, else 0
  int *b;
} Outcomes;

// Illustrative data, not measurements: every task has a difficulty from 0 to 99, and a system passes
// it when its skill, moved up or down by as much as `luck`, is above the difficulty. Both systems meet
// the same difficulty, which is what makes their outcomes go together.
static Outcomes make_outcomes(int tasks, int skill_a, int skill_b, int luck, AvPrng *prng) {
  Outcomes made = {AV_NEW(int, tasks), AV_NEW(int, tasks)};
  for (int task = 0; task < tasks; task++) {
    const int difficulty = av_prng_next_int(prng, 100);
    const int luck_a = av_prng_next_int(prng, 2 * luck + 1) - luck;
    const int luck_b = av_prng_next_int(prng, 2 * luck + 1) - luck;
    made.a[task] = skill_a + luck_a > difficulty ? 1 : 0;
    made.b[task] = skill_b + luck_b > difficulty ? 1 : 0;
  }
  return made;
}

// The four numbers the table shows. Paired, the tasks sorted by what the two systems did: both passed,
// only A, only B, both failed. Unpaired, each system on its own: A passed, A failed, B passed, B failed.
static Counts count_outcomes(const int *a, const int *b, int n, bool paired) {
  Counts counts = {{0, 0, 0, 0}};
  for (int i = 0; i < n; i++) {
    if (paired) {
      counts.c[2 * (1 - a[i]) + (1 - b[i])]++;
    } else {
      counts.c[1 - a[i]]++;
      counts.c[3 - b[i]]++;
    }
  }
  return counts;
}

// Draw as many tasks as there are, with replacement, and count the outcomes among the draws, in the
// order of `count_outcomes`. Paired, both systems are scored on the same draws; unpaired, each gets
// draws of its own.
static Counts resample(const int *a, const int *b, int n, bool paired, AvPrng *prng) {
  Counts drawn = {{0, 0, 0, 0}};
  for (int draw = 0; draw < n; draw++) {
    const int i = av_prng_next_int(prng, n);
    if (paired) {
      drawn.c[2 * (1 - a[i]) + (1 - b[i])]++;
    } else {
      const int j = av_prng_next_int(prng, n);
      drawn.c[1 - a[i]]++;
      drawn.c[3 - b[j]]++;
    }
  }
  return drawn;
}

// A's passes minus B's. Tasks both passed or both failed cancel, so paired it is "only A" minus
// "only B".
static int difference(const Counts *counts, bool paired) {
  return paired ? counts->c[1] - counts->c[2] : counts->c[0] - counts->c[2];
}

// The bar a difference falls in: bar 0 starts at `low` and every bar is `width` tasks wide.
// Differences beyond the ends go in the end bars.
static int bin_of(int value, int low, int width) {
  if (value < low) return 0;
  const int bar = (value - low) / width;
  return bar < BINS - 1 ? bar : BINS - 1;
}

typedef struct {
  int lower;  // the bounds of the middle 95% of the differences
  int upper;
  int ahead;  // resamples in which A was ahead
  int level;  // resamples in which the two were level
} Spread;

// Resample `resamples` times and summarise the differences.
static Spread bootstrap(const int *a, const int *b, int n, bool paired, int resamples, int low, int width,
                        AvPrng *prng, AvArray *bars, AvGrid *outcomes, AvTracer *t) {
  int *tally = AV_NEW(int, 2 * n + 1);  // tally[d + n] counts the resamples with difference d
  int heights[BINS] = {0};
  const int batch = resamples / 10 > 1 ? resamples / 10 : 1;
  for (int r = 0; r < resamples; r++) {
    const Counts drawn = resample(a, b, n, paired, prng);
    const int d = difference(&drawn, paired);
    tally[d + n]++;
    heights[bin_of(d, low, width)]++;
    if (r < DETAILED) {  // the first few, in full
      for (int row = 0; row < 4; row++) av_grid_set(outcomes, row, DRAWN, drawn.c[row]);
      av_set(t, "difference in this resample", av_int(d));
    }
    if (r < DETAILED || (r + 1) % batch == 0 || r + 1 == resamples) {
      av_set(t, "resamples", av_int(r + 1));
      for (int k = 0; k < BINS; k++) {
        if (heights[k] != av_array_peek(bars, k)) av_array_set(bars, k, heights[k]);
      }
    }
  }
  // The middle 95%: step over the lowest and the highest 2.5% of the sorted differences.
  const int skip = resamples * 25 / 1000;
  int lower = -n;
  int below = tally[0];
  while (below <= skip) {
    lower++;
    below += tally[lower + n];
  }
  int upper = n;
  int above = tally[2 * n];
  while (above <= skip) {
    upper--;
    above += tally[upper + n];
  }
  int ahead = 0;
  for (int d = 1; d <= n; d++) ahead += tally[d + n];
  return (Spread){lower, upper, ahead, tally[n]};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Counts towards the difference");
  av_legend(t, "pivot", "No difference");
  const int n = (int)av_get_int(input, "tasks");
  const bool paired = av_get_bool(input, "paired");
  const int resamples = (int)av_get_int(input, "resamples");
  const int low = (int)av_get_int(input, "low");
  const int width = (int)av_get_int(input, "bin");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Outcomes made = make_outcomes(n, (int)av_get_int(input, "skill_a"), (int)av_get_int(input, "skill_b"),
                                      (int)av_get_int(input, "luck"), &prng);
  static const char *const paired_rows[] = {"both pass", "only A", "only B", "both fail"};
  static const char *const unpaired_rows[] = {"A passes", "A fails", "B passes", "B fails"};
  static const char *const columns[] = {"tasks", "drawn"};
  AvGrid *outcomes = av_table(t, "outcomes", paired ? paired_rows : unpaired_rows, 4, columns, 2);
  const Counts counts = count_outcomes(made.a, made.b, n, paired);
  for (int row = 0; row < 4; row++) av_grid_set(outcomes, row, TASKS, counts.c[row]);
  av_grid_mark(outcomes, paired ? 1 : 0, TASKS, "active");
  av_grid_mark(outcomes, 2, TASKS, "active");
  const int observed = difference(&counts, paired);
  av_set(t, "observed difference", av_int(observed));
  AvArray *bars = av_array(t, "differences", AV_NEW(int, BINS), BINS);
  av_array_mark(bars, bin_of(0, low, width), "pivot");
  av_notef(t,
           "Each bar counts the resamples whose difference falls in a range %d %s wide. Bar 0 starts at %d, and the "
           "marked bar holds a difference of zero",
           width, width == 1 ? "task" : "tasks", low);
  const Spread spread = bootstrap(made.a, made.b, n, paired, resamples, low, width, &prng, bars, outcomes, t);
  av_array_range(bars, "95%", bin_of(spread.lower, low, width), bin_of(spread.upper, low, width));
  av_set(t, "interval", av_str(av_format("%d to %d", spread.lower, spread.upper)));
  av_set(t, "A ahead", av_int(spread.ahead));
  const int passes_a = paired ? counts.c[0] + counts.c[1] : counts.c[0];
  const int passes_b = paired ? counts.c[0] + counts.c[2] : counts.c[2];
  const char *verdict = spread.lower <= 0 && 0 <= spread.upper
                            ? "the interval includes 0, so this eval cannot tell the two apart"
                            : "the interval excludes 0, so the difference is unlikely to be an accident of the task set";
  av_notef(t,
           "A passes %d of %d tasks and B %d: %d apart. In %d of %d %s resamples A is ahead (%d level), and 95%% of the "
           "differences lie from %d to %d tasks: %s",
           passes_a, n, passes_b, observed, spread.ahead, resamples, paired ? "paired" : "unpaired", spread.level,
           spread.lower, spread.upper, verdict);
}

ALGOVIZ_TOPIC("agents/paired-bootstrap", run);
