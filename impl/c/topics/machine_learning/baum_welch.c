// Baum-Welch: learn the probabilities of a hidden Markov model from a sequence of observations alone.
//
// Each round is one step of expectation-maximisation. The forward table holds alpha[s][t], the probability of
// the first t + 1 observations ending in state s; the backward table holds beta[s][t], the probability of the
// rest given state s at step t. Their product, divided by the probability of the whole sequence, is how likely
// state s was at step t. Adding these up gives expected counts: how often each state started the sequence,
// moved to each state, and showed each symbol. Dividing the counts by their totals gives the new model. The
// probability of the observations can only go up from one round to the next.
#include "algoviz/topic.h"

// start[s], transition[r][s] and emission[s][o], kept in one table: one row per state.
typedef struct {
  AvGrid *table;
  int n;
  int m;
} Model;

static double start_of(const Model *model, int s) { return av_grid_real_value(model->table, s, 0); }
static double transition(const Model *model, int r, int s) { return av_grid_real_value(model->table, r, 1 + s); }
static double emission(const Model *model, int s, int o) { return av_grid_real_value(model->table, s, 1 + model->n + o); }

// alpha[s][t] = P(o_0 .. o_t, state s at t). Returns P(all observations).
static double forward(const Model *model, AvGrid *alpha, const int *observations, int steps) {
  for (int s = 0; s < model->n; s++) av_grid_set_real(alpha, s, 0, start_of(model, s) * emission(model, s, observations[0]));
  for (int t = 1; t < steps; t++) {
    for (int s = 0; s < model->n; s++) {
      double total = 0.0;
      for (int r = 0; r < model->n; r++) total += av_grid_real_value(alpha, r, t - 1) * transition(model, r, s);
      av_grid_set_real(alpha, s, t, total * emission(model, s, observations[t]));
    }
  }
  double likelihood = 0.0;
  for (int s = 0; s < model->n; s++) likelihood += av_grid_real_value(alpha, s, steps - 1);
  return likelihood;
}

// beta[s][t] = P(o_t+1 .. o_T-1 | state s at t).
static void backward(const Model *model, AvGrid *beta, const int *observations, int steps) {
  const int last = steps - 1;
  for (int s = 0; s < model->n; s++) av_grid_set_real(beta, s, last, 1.0);
  for (int t = last - 1; t >= 0; t--) {
    for (int s = 0; s < model->n; s++) {
      double total = 0.0;
      for (int r = 0; r < model->n; r++) {
        total += transition(model, s, r) * emission(model, r, observations[t + 1]) * av_grid_real_value(beta, r, t + 1);
      }
      av_grid_set_real(beta, s, t, total);
    }
  }
}

// Fill the counts table, laid out like the model: expected starts, moves and emissions of each state.
static void expected_counts(const Model *model, const AvGrid *alpha, const AvGrid *beta, AvGrid *counts,
                            const int *observations, int steps, double likelihood) {
  const int n = model->n;
  for (int s = 0; s < n; s++) {
    av_grid_set_real(counts, s, 0, av_grid_real_value(alpha, s, 0) * av_grid_real_value(beta, s, 0) / likelihood);
  }
  for (int r = 0; r < n; r++) {
    for (int s = 0; s < n; s++) {
      double total = 0.0;  // expected number of moves r -> s: the sum over t of xi_t(r, s)
      for (int t = 0; t < steps - 1; t++) {
        total += av_grid_real_value(alpha, r, t) * transition(model, r, s) * emission(model, s, observations[t + 1]) *
                 av_grid_real_value(beta, s, t + 1);
      }
      av_grid_set_real(counts, r, 1 + s, total / likelihood);
    }
  }
  for (int s = 0; s < n; s++) {
    for (int o = 0; o < model->m; o++) {
      double total = 0.0;  // expected number of times state s shows symbol o: the sum of gamma_t(s) where o_t = o
      for (int t = 0; t < steps; t++) {
        if (observations[t] == o) total += av_grid_real_value(alpha, s, t) * av_grid_real_value(beta, s, t);
      }
      av_grid_set_real(counts, s, 1 + n + o, total / likelihood);
    }
  }
}

// Each part of each row of the model becomes the matching counts divided by their total.
static void re_estimate(Model *model, const AvGrid *counts) {
  const int n = model->n;
  double starts = 0.0;
  for (int s = 0; s < n; s++) starts += av_grid_real_value(counts, s, 0);
  for (int s = 0; s < n; s++) av_grid_set_real(model->table, s, 0, av_grid_real_value(counts, s, 0) / starts);
  const int parts[2][2] = {{1, 1 + n}, {1 + n, 1 + n + model->m}};
  for (int part = 0; part < 2; part++) {
    const int lo = parts[part][0];
    const int hi = parts[part][1];
    for (int s = 0; s < n; s++) {
      double total = 0.0;
      for (int c = lo; c < hi; c++) total += av_grid_real_value(counts, s, c);
      if (total == 0.0) continue;  // the state is never visited: keep its old probabilities
      for (int c = lo; c < hi; c++) av_grid_set_real(model->table, s, c, av_grid_real_value(counts, s, c) / total);
    }
  }
}

typedef struct {
  AvGrid *alpha;
  AvGrid *beta;
  AvGrid *counts;
  AvPlot *chart;
} Views;

// Run the rounds; show the first `shown` in full and only the log-likelihood of the others.
static double baum_welch(Model *model, const Views *views, AvTracer *t, const int *observations, int steps, int rounds,
                         int shown) {
  double log_likelihood = 0.0;
  for (int round = 1; round <= rounds; round++) {
    if (round > shown) av_pause(t);
    const double likelihood = forward(model, views->alpha, observations, steps);
    log_likelihood = av_log(likelihood);
    av_resume(t);
    av_plot_add(views->chart, "log-likelihood", round - 1, log_likelihood);
    av_set(t, "log-likelihood", av_real(log_likelihood));
    if (round > shown) av_pause(t);
    backward(model, views->beta, observations, steps);
    expected_counts(model, views->alpha, views->beta, views->counts, observations, steps, likelihood);
    re_estimate(model, views->counts);
    av_resume(t);
    av_set(t, "round", av_int(round));
    if (round == shown && rounds > shown) av_note(t, "Skipping ahead: from here on only the log-likelihood is shown");
  }
  for (int r = 0; r < model->n; r++) {  // the model as it ends up, after the rounds that were not shown
    for (int c = 0; c < av_grid_cols(model->table); c++) {
      av_grid_set_real(model->table, r, c, av_grid_real_value(model->table, r, c));
    }
  }
  log_likelihood = av_log(forward(model, views->alpha, observations, steps));
  av_plot_add(views->chart, "log-likelihood", rounds, log_likelihood);
  av_set(t, "log-likelihood", av_real(log_likelihood));
  return log_likelihood;
}

static void run(const AvJson *input, AvTracer *t) {
  const int n = av_len(av_get(input, "states"));
  const char **states = av_as_strs(av_get(input, "states"));
  const int m = av_len(av_get(input, "symbols"));
  const char **symbols = av_as_strs(av_get(input, "symbols"));
  const int steps = av_len(av_get(input, "observations"));
  const int *observations = av_as_ints(av_get(input, "observations"));
  const char **rows = AV_NEW(const char *, n);
  for (int s = 0; s < n; s++) rows[s] = states[s];
  const int ncolumns = 1 + n + m;
  const char **columns = AV_NEW(const char *, ncolumns);
  columns[0] = "start";
  for (int s = 0; s < n; s++) columns[1 + s] = av_format("to %.1s", states[s]);
  for (int o = 0; o < m; o++) columns[1 + n + o] = av_format("shows %s", symbols[o]);
  AvJson *spec = av_json_object();
  AvJson *values = av_json_put(spec, "values", av_json(av_json_array()));
  for (int s = 0; s < n; s++) {
    AvJson *row = av_json_push(values, av_json(av_json_array()));
    av_json_push(row, av_json(av_at(av_get(input, "start"), s)));
    const AvJson *moves = av_at(av_get(input, "transition"), s);
    for (int k = 0; k < av_len(moves); k++) av_json_push(row, av_json(av_at(moves, k)));
    const AvJson *shows = av_at(av_get(input, "emission"), s);
    for (int k = 0; k < av_len(shows); k++) av_json_push(row, av_json(av_at(shows, k)));
  }
  const char *seen = "";
  for (int k = 0; k < steps; k++) seen = av_format("%s%s%s", seen, k > 0 ? " " : "", symbols[observations[k]]);
  av_set(t, "observations", av_str(seen));
  av_json_put(spec, "row_labels", av_str_list(rows, n));
  av_json_put(spec, "col_labels", av_str_list(columns, ncolumns));
  AvGrid *table = av_grid(t, "model", spec);
  const char **step_labels = AV_NEW(const char *, steps);
  for (int k = 0; k < steps; k++) step_labels[k] = av_format("%.1s", symbols[observations[k]]);
  AvGrid *alpha = av_table(t, "forward", rows, n, step_labels, steps);
  AvGrid *beta = av_table(t, "backward", rows, n, step_labels, steps);
  AvGrid *counts = av_table(t, "expected counts", rows, n, columns, ncolumns);
  AvPlot *chart = av_plot(t, "training", ((const char *[]){"log-likelihood"}), 1, "round", "log P(observations)");
  Model model = {table, n, m};
  const Views views = {alpha, beta, counts, chart};
  baum_welch(&model, &views, t, observations, steps, (int)av_get_int(input, "rounds"), (int)av_get_int(input, "shown"));
}

ALGOVIZ_TOPIC("machine-learning/baum-welch", run);
