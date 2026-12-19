// PPO's clipped objective on a three-armed bandit. A policy (a softmax over one preference per arm) collects a
// batch of pulls; each pull's advantage is its reward minus the batch's average. Then several epochs of gradient
// ascent reuse that one batch. Every step weighs a pull by the probability ratio new policy / old policy, which
// starts at 1 and drifts as the policy changes. Without clipping nothing stops the drift: a lucky batch can push
// the policy onto one arm so hard that it never tries the others again. The clipped objective takes the smaller
// of ratio * advantage and clip(ratio, 1 - epsilon, 1 + epsilon) * advantage, so once a pull's ratio has left
// the band in the direction its advantage favours, that pull stops pushing.
//
// The bandit's rewards are scripted (a mean per arm plus Gaussian noise from the shared generator); the policy,
// the ratios and the updates are the real computation.
#include <math.h>

#include "algoviz/topic.h"

enum { kMean = 0, kTaken = 1, kAdvantage = 2, kOld = 3, kNew = 4, kRatio = 5 };  // the batch table's columns

// Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow.
static double *softmax(const double *preferences, int n) {
  double top = preferences[0];
  for (int k = 0; k < n; k++) {
    if (preferences[k] > top) top = preferences[k];
  }
  double *weights = AV_NEW(double, n);
  for (int k = 0; k < n; k++) weights[k] = av_exp(preferences[k] - top);
  double total = 0.0;
  for (int k = 0; k < n; k++) total += weights[k];
  for (int k = 0; k < n; k++) weights[k] /= total;
  return weights;
}

// The arm whose slice of [0, 1) contains u, the slices being as wide as the probabilities.
static int sample(const double *probabilities, int n, double u) {
  double edge = 0.0;
  const int last = n - 1;
  for (int arm = 0; arm < last; arm++) {
    edge += probabilities[arm];
    if (u < edge) return arm;
  }
  return last;
}

// The number to two decimal places without trailing zeros, written the same way in every language.
static const char *decimal(double value) {
  const long long hundredths = (long long)(fabs(value) * 100.0 + 0.5);
  const char *text = av_format("%lld", hundredths / 100);
  if (hundredths % 100 != 0) {
    text = av_format("%s.%lld", text, hundredths % 100 / 10);
    if (hundredths % 10 != 0) text = av_format("%s%lld", text, hundredths % 10);
  }
  return value < 0.0 && hundredths > 0 ? av_format("-%s", text) : text;
}

// The average reward the policy would earn: known here because the bandit is scripted.
static double expected_return(const double *policy, const double *means, int n) {
  double total = 0.0;
  for (int arm = 0; arm < n; arm++) total += policy[arm] * means[arm];
  return total;
}

// One batch of pulls: the arms and their advantages.
typedef struct {
  AvInts arms;
  AvReals advantages;
} Batch;

// One training run. No epsilon (has_epsilon false) means the plain, unclipped surrogate objective.
typedef struct {
  const double *means;
  int n;
  double noise;
  bool has_epsilon;
  double epsilon;
  double rate;
  AvPrng prng;
  double *preference;
} Learner;

static Learner new_learner(const double *means, int n, double noise, bool has_epsilon, double epsilon, double rate,
                           uint64_t seed) {
  return (Learner){means, n, noise, has_epsilon, epsilon, rate, av_prng(seed), AV_NEW(double, n)};
}

// Pull `size` arms from the current policy.
static Batch collect(Learner *l, int size) {
  const double *policy = softmax(l->preference, l->n);
  Batch batch = {{0}, {0}};
  AvReals rewards = {0};
  for (int i = 0; i < size; i++) {
    const int arm = sample(policy, l->n, av_prng_next_double(&l->prng));
    av_push(&batch.arms, arm);
    const double gaussian = av_prng_next_gaussian(&l->prng);
    av_push(&rewards, l->means[arm] + l->noise * gaussian);
  }
  double average = 0.0;
  for (int i = 0; i < rewards.len; i++) average += rewards.items[i];
  average /= size;
  for (int i = 0; i < rewards.len; i++) av_push(&batch.advantages, rewards.items[i] - average);
  return batch;
}

// One step of gradient ascent on the surrogate objective over the whole batch.
static void epoch(Learner *l, const Batch *batch, const double *old) {
  const double *policy = softmax(l->preference, l->n);
  double *gradient = AV_NEW(double, l->n);
  for (int i = 0; i < batch->arms.len; i++) {
    const int arm = batch->arms.items[i];
    const double advantage = batch->advantages.items[i];
    const double ratio = policy[arm] / old[arm];
    if (l->has_epsilon) {
      if (advantage > 0.0 && ratio > 1.0 + l->epsilon) continue;  // clipped: this pull has pushed its arm up enough
      if (advantage < 0.0 && ratio < 1.0 - l->epsilon) continue;  // clipped: it has pushed its arm down enough
    }
    // d(ratio)/d preference(k) = ratio * (1 if k is the arm pulled, else 0, minus policy[k])
    for (int k = 0; k < l->n; k++) {
      gradient[k] += advantage * ratio * ((k == arm ? 1.0 : 0.0) - policy[k]);
    }
  }
  for (int k = 0; k < l->n; k++) {
    l->preference[k] += l->rate * gradient[k] / (double)batch->arms.len;
  }
}

// The arm the policy pulls most often; the first of them if several tie.
static int most_likely(const double *policy, int n) {
  int top = 0;
  for (int arm = 0; arm < n; arm++) {
    if (policy[arm] > policy[top]) top = arm;
  }
  return top;
}

// Whether the run has an epsilon, and in *epsilon its value.
static bool epsilon_of(const AvJson *run, double *epsilon) {
  if (av_is_null(av_get(run, "epsilon"))) return false;
  *epsilon = av_get_real(run, "epsilon");
  return true;
}

// A whole training run, untraced. Returns the final policy.
static double *train(const double *means, int n, double noise, bool has_epsilon, double epsilon, double rate,
                     uint64_t seed, int iterations, int batch_size, int epochs) {
  Learner learner = new_learner(means, n, noise, has_epsilon, epsilon, rate, seed);
  for (int i = 0; i < iterations; i++) {
    const double *old = softmax(learner.preference, n);
    const Batch batch = collect(&learner, batch_size);
    for (int e = 0; e < epochs; e++) epoch(&learner, &batch, old);
  }
  return softmax(learner.preference, n);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Outside the clip band");
  const AvJson *given = av_get(input, "arms");
  const int arms = av_len(given);
  const char **names = AV_NEW(const char *, arms);
  double *means = AV_NEW(double, arms);
  for (int k = 0; k < arms; k++) {
    names[k] = av_get_str(av_at(given, k), "name");
    means[k] = av_get_real(av_at(given, k), "mean");
  }
  const AvJson *runs = av_get(input, "runs");
  const int run_count = av_len(runs);
  const char **run_names = AV_NEW(const char *, run_count);
  for (int r = 0; r < run_count; r++) run_names[r] = av_get_str(av_at(runs, r), "name");
  const int iterations = (int)av_get_int(input, "iterations");
  const int batch_size = (int)av_get_int(input, "batch");
  const int epochs = (int)av_get_int(input, "epochs");
  const double noise = av_get_real(input, "noise");
  const double rate = av_get_real(input, "rate");
  const uint64_t seed = (uint64_t)av_get_int(input, "seed");
  int best = 0;
  for (int arm = 0; arm < arms; arm++) {
    if (means[arm] > means[best]) best = arm;
  }
  AvPlot *returns = av_plot(t, "return", run_names, run_count, "iteration", "expected reward");
  av_plot_reference(returns, "best arm", means[best]);
  double epsilon = 0.0;
  const bool has_epsilon = epsilon_of(av_at(runs, 0), &epsilon);  // the first run is shown in detail
  AvPlot *ratios = av_plot_with(t, "ratio", names, arms, "iteration", "new / old probability",
                                ((AvPlotOptions){.log_y = true}));
  if (has_epsilon) {
    av_plot_reference(ratios, "1 + epsilon", 1.0 + epsilon);
    if (epsilon < 1.0) av_plot_reference(ratios, "1 - epsilon", 1.0 - epsilon);  // a ratio cannot fall below 0
  }
  const char *columns[] = {"mean", "pulls", "advantage", "old", "new", "ratio"};
  AvGrid *table = av_table(t, "batch", names, arms, columns, 6);
  for (int arm = 0; arm < arms; arm++) av_grid_set_real(table, arm, kMean, means[arm]);
  Learner *learners = AV_NEW(Learner, run_count);
  for (int r = 0; r < run_count; r++) {
    double run_epsilon = 0.0;
    const bool clipped = epsilon_of(av_at(runs, r), &run_epsilon);
    learners[r] = new_learner(means, arms, noise, clipped, run_epsilon, rate, seed);
  }
  for (int r = 0; r < run_count; r++) {
    av_plot_add(returns, run_names[r], 0, expected_return(softmax(learners[r].preference, arms), means, arms));
  }
  for (int iteration = 1; iteration <= iterations; iteration++) {
    av_set(t, "iteration", av_int(iteration));
    for (int r = 0; r < run_count; r++) {
      Learner *learner = &learners[r];
      const double *old = softmax(learner->preference, arms);
      const Batch batch = collect(learner, batch_size);
      for (int e = 0; e < epochs; e++) epoch(learner, &batch, old);
      const double *policy = softmax(learner->preference, arms);
      if (r == 0) {
        for (int arm = 0; arm < arms; arm++) {
          int pulls = 0;
          double total = 0.0;
          for (int i = 0; i < batch.arms.len; i++) {
            if (batch.arms.items[i] == arm) {
              pulls++;
              total += batch.advantages.items[i];
            }
          }
          const double ratio = policy[arm] / old[arm];
          av_grid_set(table, arm, kTaken, pulls);
          if (pulls > 0) {
            av_grid_set_real(table, arm, kAdvantage, total / pulls);
          } else {
            av_grid_set_text(table, arm, kAdvantage, "-");
          }
          av_grid_set_real(table, arm, kOld, old[arm]);
          av_grid_set_real(table, arm, kNew, policy[arm]);
          av_grid_set_real(table, arm, kRatio, ratio);
          const bool outside = has_epsilon && (ratio > 1.0 + epsilon || ratio < 1.0 - epsilon);
          av_grid_mark(table, arm, kRatio, outside ? "rejected" : "idle");
          av_plot_add(ratios, names[arm], iteration, ratio);
        }
      }
      av_plot_add(returns, run_names[r], iteration, expected_return(policy, means, arms));
    }
  }
  for (int r = 0; r < run_count; r++) {
    const double *policy = softmax(learners[r].preference, arms);
    const int top = most_likely(policy, arms);
    av_notef(t, "%s: expected reward %s of a possible %s; the policy pulls %s %d%% of the time", run_names[r],
             decimal(expected_return(policy, means, arms)), decimal(means[best]), names[top],
             (int)(policy[top] * 100.0 + 0.5));
  }
  const int trials = (int)av_get_int(input, "trials");
  const char *summary = "";
  for (int r = 0; r < run_count; r++) {
    int locked = 0;
    double earned = 0.0;
    double run_epsilon = 0.0;
    const bool clipped = epsilon_of(av_at(runs, r), &run_epsilon);
    for (int trial = 1; trial <= trials; trial++) {
      const double *policy =
          train(means, arms, noise, clipped, run_epsilon, rate, (uint64_t)trial, iterations, batch_size, epochs);
      const int top = most_likely(policy, arms);
      if (top != best && policy[top] >= 0.9) locked++;
      earned += expected_return(policy, means, arms);
    }
    if (r > 0) summary = av_format("%s; ", summary);
    summary = av_format("%s%s ends locked onto a worse arm in %d and earns %s on average", summary, run_names[r], locked,
                        decimal(earned / trials));
  }
  av_notef(t, "Trained again with seeds 1 to %d: %s", trials, summary);
}

ALGOVIZ_TOPIC("game-search/ppo-clipping", run);
