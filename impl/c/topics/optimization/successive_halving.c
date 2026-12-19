// Successive halving: give every configuration a small training budget, keep the best scoring part,
// multiply the budget and repeat, so that most of the budget goes to the configurations that look best.
#include "algoviz/topic.h"

// The score a configuration would reach after some epochs of training, without measurement noise:
// it rises towards `final_score`, quickly at first, at a rate set by `speed`.
static double learning_curve(double final_score, double speed, int epochs) {
  return final_score * (1.0 - av_exp(-speed * epochs));
}

// A score as a whole number, for a bar; never below zero.
static int rounded(double score) { return score > 0.0 ? (int)(score + 0.5) : 0; }

// The configurations in order of score, best first; equal scores keep their order. An insertion sort.
static int *ranked(const AvInts *alive, const double *score) {
  const int n = alive->len;
  int *order = AV_NEW(int, n);
  for (int k = 0; k < n; k++) order[k] = alive->items[k];
  for (int i = 1; i < n; i++) {
    const int moving = order[i];
    int j = i;
    while (j > 0 && score[order[j - 1]] < score[moving]) {
      order[j] = order[j - 1];
      j--;
    }
    order[j] = moving;
  }
  return order;
}

typedef struct {
  int winner;
  int spent;     // epochs of training in all
  int *trained;  // the epochs each configuration was given
} Outcome;

// Run the rungs until one configuration is left.
//
// Training resumes where it stopped, so a configuration that is kept only costs the epochs it has not had
// yet. At the full budget the best one left wins outright.
static Outcome successive_halving(const double *finals, const double *speeds, int count, double noise,
                                  int keep_percent, int min_budget, int growth, int max_budget, AvPrng *prng,
                                  AvTracer *t) {
  AvArray *bars = av_array(t, "score", AV_NEW(int, count), count);
  const char *series[] = {"successive halving", "train all fully"};
  AvPlot *chart = av_plot(t, "budget", series, 2, "rung", "epochs spent");
  double *score = AV_NEW(double, count);
  int *trained = AV_NEW(int, count);  // the epochs each configuration has had
  AvInts alive = {0};
  for (int config = 0; config < count; config++) {
    av_push(&alive, config);
  }
  int budget = min_budget < max_budget ? min_budget : max_budget;
  int spent = 0;
  int rung = 0;
  while (true) {
    rung++;
    if (alive.len == 1) {
      budget = max_budget;  // the last one left is trained to the end
    }
    av_set(t, "rung", av_int(rung));
    av_set(t, "epochs each", av_int(budget));
    for (int k = 0; k < alive.len; k++) {
      const int config = alive.items[k];
      spent += budget - trained[config];
      trained[config] = budget;
      score[config] = learning_curve(finals[config], speeds[config], budget) + noise * av_prng_next_gaussian(prng);
      av_array_set(bars, config, rounded(score[config]));
    }
    av_set(t, "epochs spent", av_int(spent));
    av_plot_add(chart, "successive halving", rung, spent);
    av_plot_add(chart, "train all fully", rung, count * max_budget);
    if (alive.len == 1) {
      break;
    }
    int keep = alive.len * keep_percent / 100;
    if (keep < 1 || budget == max_budget) {
      keep = 1;
    }
    av_notef(t, "Rung %d is scored. Trained: %d, kept: %d, eliminated: %d", rung, alive.len, keep, alive.len - keep);
    const int *order = ranked(&alive, score);
    bool *kept = AV_NEW(bool, count);
    for (int position = 0; position < keep; position++) {
      kept[order[position]] = true;
    }
    AvInts left = {0};
    for (int k = 0; k < alive.len; k++) {
      const int config = alive.items[k];
      if (kept[config]) {
        av_push(&left, config);
      } else {
        av_array_mark(bars, config, "rejected");
      }
    }
    alive = left;
    if (alive.len == 1 && budget == max_budget) {
      break;
    }
    budget = budget * growth < max_budget ? budget * growth : max_budget;
  }
  av_array_mark(bars, alive.items[0], "done");
  return (Outcome){alive.items[0], spent, trained};
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Eliminated");
  av_legend(t, "done", "Winner");
  av_legend(t, "target", "Best at the full budget");
  const AvJson *configurations = av_get(input, "configurations");
  const int count = av_len(configurations);
  double *finals = AV_NEW(double, count);
  double *speeds = AV_NEW(double, count);
  for (int k = 0; k < count; k++) {
    finals[k] = av_at_real(av_at(configurations, k), 0);
    speeds[k] = av_at_real(av_at(configurations, k), 1);
  }
  const int max_budget = (int)av_get_int(input, "max_budget");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const Outcome outcome =
      successive_halving(finals, speeds, count, av_get_real(input, "noise"), (int)av_get_int(input, "keep_percent"),
                         (int)av_get_int(input, "min_budget"), (int)av_get_int(input, "growth"), max_budget, &prng, t);
  const int winner = outcome.winner;

  // What nobody running the search gets to see: every configuration trained to the end, without noise.
  double *truth = AV_NEW(double, count);
  int *shown = AV_NEW(int, count);
  for (int config = 0; config < count; config++) {
    truth[config] = learning_curve(finals[config], speeds[config], max_budget);
    shown[config] = rounded(truth[config]);
  }
  int best = 0;
  for (int config = 1; config < count; config++) {
    if (truth[config] > truth[best]) {
      best = config;
    }
  }
  AvArray *reveal = av_array(t, "score at the full budget", shown, count);
  av_array_mark(reveal, best, "target");
  av_array_mark(reveal, winner, "done");
  const char *cost =
      av_format("The search spent %d epochs; training all %d fully takes %d", outcome.spent, count, count * max_budget);
  if (winner == best) {
    av_notef(t, "Configuration %d won and is also the best at the full budget. %s", winner, cost);
  } else {
    av_notef(t,
             "Configuration %d won with %d at the full budget, but configuration %d would have reached %d: it was "
             "eliminated after %d of %d epochs. %s",
             winner, rounded(truth[winner]), best, rounded(truth[best]), outcome.trained[best], max_budget, cost);
  }
}

ALGOVIZ_TOPIC("optimization/successive-halving", run);
