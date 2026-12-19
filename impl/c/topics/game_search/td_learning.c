// TD(0) prediction on a random walk: a walker starts in the middle of a chain and steps left or
// right at random until it falls off an end, earning 1 at the right end and 0 at the left. After
// every step the estimate of the state it left moves towards the reward plus the estimate of the
// state it reached: the target is bootstrapped from the estimates themselves.
#include <math.h>

#include "algoviz/topic.h"

// A learning rate as at most two decimals, e.g. 0.1 or 0.05.
static const char *rate_label(double rate) {
  const int hundredths = (int)(rate * 100.0 + 0.5);
  const int whole = hundredths / 100;
  const int fraction = hundredths % 100;
  if (fraction % 10 == 0) return av_format("%d.%d", whole, fraction / 10);
  return av_format("%d.%s%d", whole, fraction < 10 ? "0" : "", fraction);
}

// Estimates of every state's value, one set per learning rate, all learning from the same walks.
// Node 0 of the chain is the left end, nodes 1 to n the states, node n + 1 the right end.
typedef struct {
  AvGraph *chain;
  const double *rates;
  int rate_count;
  AvPrng prng;
  AvTracer *t;
  int n;
  const char **columns;
  AvGrid *table;
  AvPlot *chart;
  double **value;  // value[k][s]: the estimate of state s for rate k
} RandomWalk;

// The chance of leaving by the right end from state s: s / (n + 1).
static double true_value(const RandomWalk *w, int s) { return (double)s / (w->n + 1); }

static RandomWalk *new_walk(AvGraph *chain, const double *rates, int rate_count, uint64_t seed, AvTracer *t) {
  RandomWalk *w = AV_NEW(RandomWalk, 1);
  w->chain = chain;
  w->rates = rates;
  w->rate_count = rate_count;
  w->prng = av_prng(seed);
  w->t = t;
  w->n = av_graph_size(chain) - 2;
  w->columns = AV_NEW(const char *, rate_count);
  for (int k = 0; k < rate_count; k++) w->columns[k] = av_format("α = %s", rate_label(rates[k]));
  const char **labels = AV_NEW(const char *, w->n);
  for (int s = 1; s + 1 < av_graph_size(chain); s++) labels[s - 1] = av_graph_label(chain, s);
  const char **with_true = AV_NEW(const char *, rate_count + 1);
  with_true[0] = "true";
  for (int k = 0; k < rate_count; k++) with_true[k + 1] = w->columns[k];
  w->table = av_table(t, "values", labels, w->n, with_true, rate_count + 1);
  w->chart = av_plot(t, "error", w->columns, rate_count, "episode", "mean error");
  // Every estimate starts at 0.5; the ends are worth nothing once reached.
  w->value = AV_NEW(double *, rate_count);
  for (int k = 0; k < rate_count; k++) {
    w->value[k] = AV_NEW(double, w->n + 2);
    for (int s = 1; s <= w->n; s++) w->value[k][s] = 0.5;
  }
  for (int s = 1; s <= w->n; s++) {
    av_grid_set_real(w->table, s - 1, 0, true_value(w, s));
    for (int k = 0; k < rate_count; k++) av_grid_set_real(w->table, s - 1, k + 1, w->value[k][s]);
    av_graph_set_value(chain, s, w->value[0][s]);
  }
  av_graph_label_edge(chain, w->n, w->n + 1, "+1");
  return w;
}

// The mean distance of the estimates for rate k from the true values.
static double mean_error(const RandomWalk *w, int k) {
  double total = 0.0;
  for (int s = 1; s <= w->n; s++) total += fabs(w->value[k][s] - true_value(w, s));
  return total / w->n;
}

// Walk from the middle to an end, updating after every step. Returns the steps taken.
static int run_episode(RandomWalk *w) {
  int s = (w->n + 1) / 2;
  av_graph_mark_node(w->chain, s, "active");
  int steps = 0;
  while (0 < s && s <= w->n) {
    const int step = av_prng_next_int(&w->prng, 2);
    const int after = step == 0 ? s - 1 : s + 1;
    av_graph_mark_node(w->chain, s, "idle");
    av_graph_mark_node(w->chain, after, "active");
    const double reward = after == w->n + 1 ? 1.0 : 0.0;
    for (int k = 0; k < w->rate_count; k++) {
      const double target = reward + w->value[k][after];  // bootstrapped: the reward plus the estimate of where the walk went
      const double delta = target - w->value[k][s];
      av_set(w->t, av_format("TD error, %s", w->columns[k]), av_real(delta));
      w->value[k][s] += w->rates[k] * delta;
      av_grid_set_real(w->table, s - 1, k + 1, w->value[k][s]);
    }
    av_graph_set_value(w->chain, s, w->value[0][s]);
    s = after;
    steps++;
  }
  av_graph_mark_node(w->chain, s, "idle");
  for (int k = 0; k < w->rate_count; k++) av_set(w->t, av_format("TD error, %s", w->columns[k]), av_null());
  return steps;
}

// After the first episode, say which estimates moved, if only one did.
static void first_lesson(RandomWalk *w) {
  AvInts changed = {0};
  for (int s = 1; s <= w->n; s++) {
    if (w->value[0][s] != 0.5) av_push(&changed, s);
  }
  if (changed.len == 1) {
    av_notef(w->t,
             "Only %s changed: with every estimate at 0.5 and no reward on the way, the TD error is 0 until the walk "
             "reaches an end",
             av_graph_label(w->chain, changed.items[0]));
  }
}

static void plot_errors(RandomWalk *w, int episode) {
  for (int k = 0; k < w->rate_count; k++) av_plot_add(w->chart, w->columns[k], episode, mean_error(w, k));
}

// Bring the table and the chain up to date, given the estimates they showed last.
static void show_changes(RandomWalk *w, double *const *on_screen) {
  for (int s = 1; s <= w->n; s++) {
    for (int k = 0; k < w->rate_count; k++) {
      if (w->value[k][s] != on_screen[k][s]) av_grid_set_real(w->table, s - 1, k + 1, w->value[k][s]);
    }
    if (w->value[0][s] != on_screen[0][s]) av_graph_set_value(w->chain, s, w->value[0][s]);
  }
}

static void remember(const RandomWalk *w, double **on_screen) {
  for (int k = 0; k < w->rate_count; k++) {
    memcpy(on_screen[k], w->value[k], sizeof(double) * (size_t)(w->n + 2));
  }
}

// Run the episodes. The first `shown` are recorded step by step, the rest only every
// `every` episodes, by what they changed.
static void learn(RandomWalk *w, int episodes, int shown, int every) {
  AvTracer *t = w->t;
  double **on_screen = AV_NEW(double *, w->rate_count);
  for (int k = 0; k < w->rate_count; k++) on_screen[k] = AV_NEW(double, w->n + 2);
  remember(w, on_screen);
  for (int episode = 1; episode <= episodes; episode++) {
    if (episode <= shown) {
      av_set(t, "episode", av_int(episode));
      run_episode(w);
      plot_errors(w, episode);
      if (episode == 1) first_lesson(w);
      if (episode == shown && shown < episodes) {
        av_notef(t, "From here on the trace skips ahead, showing the estimates every %d episodes", every);
        remember(w, on_screen);
        av_pause(t);  // the episodes run on, but their steps are not recorded
      }
    } else {
      run_episode(w);
      if (episode % every == 0 || episode == episodes) {
        av_resume(t);
        av_set(t, "episode", av_int(episode));
        show_changes(w, on_screen);
        plot_errors(w, episode);
        remember(w, on_screen);
        av_pause(t);
      }
    }
  }
  av_resume(t);
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "active", "Walker");
  AvGraph *chain = av_graph(t, "chain", av_get(input, "chain"), NULL);
  const AvJson *rates = av_get(input, "rates");
  RandomWalk *walk = new_walk(chain, av_as_reals(rates), av_len(rates), (uint64_t)av_get_int(input, "seed"), t);
  learn(walk, (int)av_get_int(input, "episodes"), (int)av_get_int(input, "shown"), (int)av_get_int(input, "every"));
}

ALGOVIZ_TOPIC("game-search/td-learning", run);
