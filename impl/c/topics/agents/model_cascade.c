// Model routing by cascade: every request goes to a cheap model first, which answers and says how
// confident it is. If the confidence is below a threshold the request escalates to a costly model, and its
// answer is used instead. Sweeping the threshold trades cost against accuracy, and how good the trade is
// depends on whether the cheap model's confidence can be trusted.
#include "algoviz/topic.h"

enum { DIFFICULTY = 0, CONFIDENCE = 1, CHEAP_RIGHT = 2, COSTLY_RIGHT = 3 };  // the rows of the table of requests
enum { ESCALATED = 0, COST = 1, CORRECT = 2 };                                // the columns of the sweep

typedef struct {
  int escalated;
  int cost;
  int correct;
} Result;

// Stand-ins for the two models. The cheap one is right with probability (100 - difficulty) percent; its
// confidence is 100 - difficulty give or take 10 if it is trustworthy, or a high number that has nothing
// to do with the difficulty if it is overconfident. The costly one is right costly_accuracy percent of the
// time whatever the difficulty.
static void stand_in_models(const int *difficulties, int n, bool overconfident, int costly_accuracy, AvPrng *prng,
                            AvGrid *requests) {
  for (int r = 0; r < n; r++) {
    const int difficulty = difficulties[r];
    const bool cheap_right = av_prng_next_int(prng, 100) >= difficulty;
    const int noise = av_prng_next_int(prng, 21);
    int confidence = overconfident ? 75 + noise : 100 - difficulty + noise - 10;
    if (confidence > 99) confidence = 99;
    if (confidence < 0) confidence = 0;
    const bool costly_right = av_prng_next_int(prng, 100) < costly_accuracy;
    av_grid_set(requests, DIFFICULTY, r, difficulty);
    av_grid_set(requests, CONFIDENCE, r, confidence);
    av_grid_set(requests, CHEAP_RIGHT, r, cheap_right ? 1 : 0);
    av_grid_set(requests, COSTLY_RIGHT, r, costly_right ? 1 : 0);
  }
}

// Route every request at one threshold. Return how many escalated, the total cost and the number of
// correct answers.
static Result cascade(AvGrid *requests, int threshold, int cheap_cost, int costly_cost) {
  int escalated = 0;
  int cost = 0;
  int correct = 0;
  for (int r = 0; r < av_grid_cols(requests); r++) {
    cost += cheap_cost;  // the cheap model always runs
    if (av_grid_value(requests, CONFIDENCE, r) < threshold) {
      escalated++;
      cost += costly_cost;
      correct += av_grid_value(requests, COSTLY_RIGHT, r);
      av_grid_mark(requests, CONFIDENCE, r, "frontier");
    } else {
      correct += av_grid_value(requests, CHEAP_RIGHT, r);
    }
  }
  return (Result){escalated, cost, correct};
}

// Run the cascade at each threshold in turn, lowest first, and chart cost against accuracy.
static Result *sweep(AvGrid *requests, const int *thresholds, int count, int cheap_cost, int costly_cost, AvGrid *table,
                     AvPlot *chart, AvTracer *t) {
  Result *results = AV_NEW(Result, count);
  const int n = av_grid_cols(requests);
  for (int k = 0; k < count; k++) {
    const int threshold = thresholds[k];
    av_set(t, "threshold", av_int(threshold));
    const Result result = cascade(requests, threshold, cheap_cost, costly_cost);
    const int row = av_grid_add_row(table, av_format("below %d", threshold));
    av_grid_set(table, row, ESCALATED, result.escalated);
    av_grid_set(table, row, COST, result.cost);
    av_grid_set(table, row, CORRECT, result.correct);
    av_plot_add(chart, "cascade", result.cost, (double)result.correct / n);
    results[k] = result;
  }
  return results;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "Escalated");
  av_legend(t, "done", "Chosen threshold");
  const int *difficulties = av_as_ints(av_get(input, "difficulties"));
  const int *thresholds = av_as_ints(av_get(input, "thresholds"));
  const int count = av_len(av_get(input, "thresholds"));
  const int n = av_len(av_get(input, "difficulties"));
  const char **columns = AV_NEW(const char *, n);
  for (int r = 0; r < n; r++) columns[r] = av_format("%d", r + 1);
  static const char *const rows[] = {"difficulty", "confidence", "cheap right", "costly right"};
  AvGrid *requests = av_table(t, "requests", rows, 4, columns, n);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  stand_in_models(difficulties, n, av_get_bool(input, "overconfident"), (int)av_get_int(input, "costly_accuracy"), &prng,
                  requests);
  static const char *const no_rows[1] = {NULL};
  static const char *const sweep_columns[] = {"escalated", "cost", "correct"};
  AvGrid *table = av_table(t, "sweep", no_rows, 0, sweep_columns, 3);
  static const char *const series[] = {"cascade", "straight line"};
  AvPlot *chart = av_plot(t, "cost against accuracy", series, 2, "total cost (cents)", "share correct");
  const Result *results = sweep(requests, thresholds, count, (int)av_get_int(input, "cheap_cost"),
                                (int)av_get_int(input, "costly_cost"), table, chart, t);
  // The straight line between the two ends is what escalating requests at random would give.
  const Result first = results[0];
  const Result last = results[count - 1];
  av_plot_add(chart, "straight line", first.cost, (double)first.correct / n);
  av_plot_add(chart, "straight line", last.cost, (double)last.correct / n);
  int best = 0;  // the cheapest threshold whose accuracy is within one answer of the best
  int most = 0;
  for (int k = 0; k < count; k++) {
    if (results[k].correct > most) most = results[k].correct;
  }
  while (results[best].correct < most - 1) best++;
  av_grid_mark(table, best, CORRECT, "done");
  const char *everything =
      av_format("Escalating everything costs %d cents for %d of %d correct. ", last.cost, last.correct, n);
  if (best == count - 1) {
    av_notef(t,
             "%sNo lower threshold comes within one answer of that: this confidence does not pick out the requests "
             "that need the costly model",
             everything);
  } else {
    const Result *chosen = &results[best];
    av_notef(t, "%sEscalating only below %d costs %d cents for %d correct", everything, thresholds[best], chosen->cost,
             chosen->correct);
  }
}

ALGOVIZ_TOPIC("agents/model-cascade", run);
