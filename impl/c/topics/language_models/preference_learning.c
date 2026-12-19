// Learning from preferences. A labeller is shown two answers at a time and says which is better. A reward
// model gives every answer a score r and is fitted by gradient ascent on the Bradley-Terry likelihood, in which
// answer w beats answer l with probability sigmoid(r_w - r_l). Direct preference optimisation (DPO) skips the
// reward model: it moves a policy, here a softmax over the same answers, so that the preferred answer of each
// pair gains probability relative to a frozen reference policy; beta sets how far from the reference it may go.
//
// The labeller is scripted: each answer has a hidden quality, and a comparison prefers the answer whose quality
// (plus, for a biased labeller, a bonus per word of length) is higher after Gaussian noise from the shared
// generator. The fitting and the DPO updates are the real computations, on five answers.
#include <math.h>

#include "algoviz/topic.h"

enum { QUALITY = 0, LENGTH = 1, REWARD = 2, REFERENCE = 3 };  // then one policy column per beta

typedef struct {
  int winner;  // the preferred answer
  int loser;   // the other answer
} Pair;

typedef AV_VEC(Pair) Pairs;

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

// Probabilities proportional to exp(logit). The largest is subtracted first so exp cannot overflow.
static double *softmax(const double *logits, int n) {
  double top = logits[0];
  for (int k = 0; k < n; k++) {
    if (logits[k] > top) top = logits[k];
  }
  double *weights = AV_NEW(double, n);
  for (int k = 0; k < n; k++) weights[k] = av_exp(logits[k] - top);
  double total = 0.0;
  for (int k = 0; k < n; k++) total += weights[k];
  for (int k = 0; k < n; k++) weights[k] /= total;
  return weights;
}

// The answers from the highest score to the lowest; equal scores keep their order.
static int *order_by(const double *scores, int n) {
  AvInts order = {0};
  for (int i = 0; i < n; i++) {
    int k = order.len;
    while (k > 0 && scores[order.items[k - 1]] < scores[i]) k--;
    av_insert(&order, k, i);
  }
  return order.items;
}

// The scripted labeller: pick two different answers and return (preferred, other).
static Pair label(AvPrng *prng, const double *quality, const int *length, int n, double noise, double length_bias) {
  const int i = av_prng_next_int(prng, n);
  int j = av_prng_next_int(prng, n - 1);
  if (j >= i) j++;
  double gap = (quality[i] + length_bias * length[i]) - (quality[j] + length_bias * length[j]);
  const double g = av_prng_next_gaussian(prng);
  gap += noise * g;
  return gap > 0.0 ? (Pair){i, j} : (Pair){j, i};
}

// Gradient ascent on the mean log-likelihood of the preferences under the Bradley-Terry model.
static double *fit_rewards(const Pairs *pairs, int n, int epochs, double rate, AvPlot *chart, const char *const *names,
                           int every) {
  double *reward = AV_NEW(double, n);
  double *gradient = AV_NEW(double, n);
  for (int epoch = 1; epoch <= epochs; epoch++) {
    for (int k = 0; k < n; k++) gradient[k] = 0.0;
    for (int p = 0; p < pairs->len; p++) {
      const int winner = pairs->items[p].winner;
      const int loser = pairs->items[p].loser;
      // How surprised the model still is.
      const double push = 1.0 - av_sigmoid(reward[winner] - reward[loser]);
      gradient[winner] += push;
      gradient[loser] -= push;
    }
    for (int k = 0; k < n; k++) reward[k] += rate * gradient[k] / (double)pairs->len;
    if (epoch % every == 0 || epoch == 1) {
      for (int k = 0; k < n; k++) av_plot_add(chart, names[k], epoch, reward[k]);
    }
  }
  return reward;
}

// DPO on a softmax policy over the answers, starting from the reference. For a pair (w, l) the margin is
// beta times how much more the policy favours w over l than the reference does; the loss is -log sigmoid(margin).
// The table shows the policy after epochs 1, 2, 4, 8 and so on: a small beta needs many more epochs.
static double *train_dpo(const Pairs *pairs, const double *reference, int n, double beta, int epochs, double rate,
                         AvGrid *table, int column) {
  double *logits = AV_NEW(double, n);
  for (int k = 0; k < n; k++) logits[k] = reference[k];
  double *gradient = AV_NEW(double, n);
  int shown = 1;  // the next epoch after which the table is brought up to date
  for (int epoch = 1; epoch <= epochs; epoch++) {
    for (int k = 0; k < n; k++) gradient[k] = 0.0;
    for (int p = 0; p < pairs->len; p++) {
      const int w = pairs->items[p].winner;
      const int l = pairs->items[p].loser;
      const double margin = beta * ((logits[w] - logits[l]) - (reference[w] - reference[l]));
      const double push = beta * (1.0 - av_sigmoid(margin));
      gradient[w] += push;
      gradient[l] -= push;
    }
    for (int k = 0; k < n; k++) logits[k] += rate * gradient[k] / (double)pairs->len;
    if (epoch == shown || epoch == epochs) {
      const double *policy = softmax(logits, n);
      for (int k = 0; k < n; k++) av_grid_set_real(table, k, column, policy[k]);
      shown *= 2;
    }
  }
  return softmax(logits, n);
}

// A probability as a whole number of percent, rounded to the nearest.
static int percent(double p) { return (int)(p * 100.0 + 0.5); }

static const char *ranking(const int *order, int n, const char *const *names) {
  const char *text = "";
  for (int i = 0; i < n; i++) text = av_format("%s%s%s", text, i > 0 ? " > " : "", names[order[i]]);
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Ranked as truly");
  av_legend(t, "rejected", "Ranked out of place");
  const AvJson *answers = av_get(input, "answers");
  const int n = av_len(answers);
  const char **names = AV_NEW(const char *, n);
  const char **rows = AV_NEW(const char *, n);
  double *quality = AV_NEW(double, n);
  int *length = AV_NEW(int, n);
  for (int k = 0; k < n; k++) {
    const AvJson *a = av_at(answers, k);
    names[k] = av_get_str(a, "name");
    rows[k] = av_format("%s: %s", av_get_str(a, "name"), av_get_str(a, "text"));
    quality[k] = av_get_real(a, "quality");
    length[k] = (int)av_get_int(a, "length");
  }
  const AvJson *betas_json = av_get(input, "betas");
  const int beta_count = av_len(betas_json);
  const double *betas = av_as_reals(betas_json);
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  AvGrid *wins = av_table(t, "wins", names, n, names, n);
  const char **columns = AV_NEW(const char *, 4 + beta_count);
  columns[0] = "quality";
  columns[1] = "length";
  columns[2] = "reward";
  columns[3] = "reference";
  for (int b = 0; b < beta_count; b++) columns[4 + b] = av_format("policy beta=%s", decimal(betas[b]));
  AvGrid *table = av_table(t, "answers", rows, n, columns, 4 + beta_count);
  const double *reference = av_as_reals(av_get(input, "reference"));
  const double *start = softmax(reference, n);
  for (int k = 0; k < n; k++) {
    av_grid_set_real(table, k, QUALITY, quality[k]);
    av_grid_set(table, k, LENGTH, length[k]);
    av_grid_set_real(table, k, REFERENCE, start[k]);
  }
  int *counts = AV_NEW(int, n * n);
  Pairs pairs = {0};
  const int comparisons = (int)av_get_int(input, "comparisons");
  for (int c = 0; c < comparisons; c++) {
    const Pair pair = label(&prng, quality, length, n, av_get_real(input, "noise"), av_get_real(input, "length_bias"));
    av_push(&pairs, pair);
    const int count = ++counts[pair.winner * n + pair.loser];
    av_grid_set(wins, pair.winner, pair.loser, count);
  }
  AvPlot *chart = av_plot(t, "reward model", names, n, "epoch", "reward");
  const int every = (int)av_get_int(input, "show_every");
  const double *reward =
      fit_rewards(&pairs, n, (int)av_get_int(input, "epochs"), av_get_real(input, "rate"), chart, names, every);
  const int *learned = order_by(reward, n);
  const int *truth = order_by(quality, n);
  bool same = true;
  for (int place = 0; place < n; place++) {
    const int k = learned[place];
    av_grid_set_real(table, k, REWARD, reward[k]);
    av_grid_mark(table, k, REWARD, k == truth[place] ? "done" : "rejected");
    if (k != truth[place]) same = false;
  }
  const char *verdict = same ? "the same order" : "a different order";
  av_notef(t, "Rewards rank the answers %s; their hidden quality ranks them %s: %s", ranking(learned, n, names),
           ranking(truth, n, names), verdict);
  for (int b = 0; b < beta_count; b++) {
    const double beta = betas[b];
    const double *policy = train_dpo(&pairs, reference, n, beta, (int)av_get_int(input, "dpo_epochs"),
                                     av_get_real(input, "dpo_rate"), table, REFERENCE + 1 + b);
    // The policy DPO aims at, if the reward model is right: the reference reweighted by exp(reward / beta).
    double *shifted = AV_NEW(double, n);
    for (int k = 0; k < n; k++) shifted[k] = reference[k] + reward[k] / beta;
    const double *target = softmax(shifted, n);
    const int top = order_by(policy, n)[0];
    av_notef(t,
             "DPO with beta = %s: the policy gives %s %d%% (the reference gave %d%%). Reweighting the reference by "
             "exp(reward / beta) predicts %d%%",
             decimal(beta), names[top], percent(policy[top]), percent(start[top]), percent(target[top]));
  }
}

ALGOVIZ_TOPIC("language-models/preference-learning", run);
