// Regret matching: two players learn a zero-sum game by playing it repeatedly against each other.
//
// After each round a player asks, for every action: how much better would I have done had I played that instead?
// These regrets are added up. The next strategy plays each action in proportion to its positive total regret (and
// uniformly when no regret is positive). The strategy of the moment keeps chasing the other player and cycles, but the
// average of the strategies played converges to a Nash equilibrium. Against a fixed opponent it finds the best reply.
#include <math.h>

#include "algoviz/topic.h"

// payoff[a][b]: what player 1 wins when it plays a and player 2 plays b
typedef const int *const *Payoff;

// A player's cumulative regrets and the sum of the strategies it has played.
typedef struct {
  int actions;
  int *regrets;
  double *strategy_sum;
} Learner;

static Learner new_learner(int actions) { return (Learner){actions, AV_NEW(int, actions), AV_NEW(double, actions)}; }

static int positive(const Learner *l) {
  int total = 0;
  for (int a = 0; a < l->actions; a++) {
    if (l->regrets[a] > 0) total += l->regrets[a];
  }
  return total;
}

// Each action in proportion to its positive regret; uniform when no regret is positive.
static double *strategy(const Learner *l) {
  const int total = positive(l);
  double *mix = AV_NEW(double, l->actions);
  for (int a = 0; a < l->actions; a++) {
    const int r = l->regrets[a];
    if (total == 0) {
      mix[a] = 1.0 / (double)l->actions;
    } else {
      mix[a] = (double)(r > 0 ? r : 0) / total;
    }
  }
  return mix;
}

// Draw an action from the current strategy, in whole numbers: a ticket for each unit of positive regret.
static int choose(const Learner *l, AvPrng *prng) {
  const int total = positive(l);
  if (total == 0) return av_prng_next_int(prng, l->actions);
  int ticket = av_prng_next_int(prng, total);
  for (int a = 0; a < l->actions; a++) {
    if (l->regrets[a] > 0) {
      if (ticket < l->regrets[a]) return a;
      ticket -= l->regrets[a];
    }
  }
  return l->actions - 1;
}

static double *average_of(const Learner *l, int rounds) {
  double *mix = AV_NEW(double, l->actions);
  for (int a = 0; a < l->actions; a++) mix[a] = l->strategy_sum[a] / rounds;
  return mix;
}

// An action drawn with probability proportional to its weight.
static int fixed_choice(AvPrng *prng, const int *weights, int n) {
  int total = 0;
  for (int a = 0; a < n; a++) total += weights[a];
  int ticket = av_prng_next_int(prng, total);
  for (int a = 0; a < n; a++) {
    if (ticket < weights[a]) return a;
    ticket -= weights[a];
  }
  return n - 1;
}

// The first player's fully mixed equilibrium strategy, if there is one: the x with x·A equal in every column (the
// second player is then indifferent) and summing to 1. Solved by Gaussian elimination; NULL if the system
// is singular or the answer has a negative entry.
static double *equilibrium(Payoff payoff, int n) {
  const int size = n + 1;
  double **rows = AV_NEW(double *, size);
  for (int j = 0; j < n; j++) {
    double *row = AV_NEW(double, n + 2);
    for (int i = 0; i < n; i++) row[i] = (double)payoff[i][j];
    row[n] = -1.0;
    row[n + 1] = 0.0;
    rows[j] = row;
  }
  double *last = AV_NEW(double, n + 2);
  for (int i = 0; i < n; i++) last[i] = 1.0;
  last[n] = 0.0;
  last[n + 1] = 1.0;
  rows[n] = last;
  for (int col = 0; col < size; col++) {
    int pivot = col;
    for (int r = col + 1; r < size; r++) {
      if (fabs(rows[r][col]) > fabs(rows[pivot][col])) pivot = r;
    }
    if (fabs(rows[pivot][col]) < 1e-12) return NULL;
    double *swap = rows[col];
    rows[col] = rows[pivot];
    rows[pivot] = swap;
    for (int r = 0; r < size; r++) {
      if (r == col) continue;
      const double factor = rows[r][col] / rows[col][col];
      for (int c = col; c <= size; c++) rows[r][c] -= factor * rows[col][c];
    }
  }
  double *x = AV_NEW(double, n);
  for (int i = 0; i < n; i++) x[i] = rows[i][size] / rows[i][i];
  for (int i = 0; i < n; i++) {
    if (x[i] < -1e-9) return NULL;
  }
  return x;
}

static int percent(double p) { return (int)(p * 100.0 + 0.5); }

// What is on screen: each learner's regrets, the strategies table and the first player's average strategy.
typedef struct {
  AvTracer *t;
  const char *const *names;
  int n;
  AvArray **bars;
  int bar_count;
  AvGrid *table;
  AvPlot *chart;
} Board;

static Board new_board(AvTracer *t, const char *const *actions, int n, int learners) {
  Board b = {t, actions, n, AV_NEW(AvArray *, learners), learners, NULL, NULL};
  for (int p = 0; p < learners; p++) {
    b.bars[p] = av_labelled_array(t, av_format("player %d regrets", p + 1), AV_NEW(int, n), n, actions);
  }
  const char *rows[] = {"P1 now", "P1 average", "P2 now", "P2 average"};
  b.table = av_table(t, "strategies", rows, 4, actions, n);
  const char **series = AV_NEW(const char *, n + 1);
  for (int a = 0; a < n; a++) series[a] = av_format("%s average", actions[a]);
  series[n] = av_format("%s now", actions[0]);
  b.chart = av_plot_with(t, "player 1 strategy", series, n + 1, "round", "probability",
                         ((AvPlotOptions){.y_min = 0, .y_max = 1}));
  return b;
}

// Add player 1's average strategy and its current chance of rock to the chart.
static void plot(Board *b, const Learner *players, int rounds) {
  const double *average = average_of(&players[0], rounds);
  for (int a = 0; a < b->n; a++) av_plot_add(b->chart, av_format("%s average", b->names[a]), rounds, average[a]);
  av_plot_add(b->chart, av_format("%s now", b->names[0]), rounds, strategy(&players[0])[0]);
}

static void show(Board *b, const Learner *players, int player_count, const double *fixed, int rounds) {
  av_set(b->t, "round", av_int(rounds));
  for (int p = 0; p < b->bar_count; p++) {
    for (int a = 0; a < b->n; a++) av_array_set(b->bars[p], a, players[p].regrets[a]);
  }
  for (int p = 0; p < 2; p++) {
    const double *now = p < player_count ? strategy(&players[p]) : fixed;
    const double *average = p < player_count ? average_of(&players[p], rounds) : fixed;
    const int row = 2 * p;
    for (int a = 0; a < b->n; a++) {
      av_grid_set(b->table, row, a, percent(now[a]));
      av_grid_set(b->table, row + 1, a, percent(average[a]));
    }
  }
  plot(b, players, rounds);
}

static const char *mix_text(const char *const *names, int n, const double *mix) {
  const char *text = "";
  for (int a = 0; a < n; a++) {
    if (a > 0) text = av_format("%s, ", text);
    text = av_format("%s%s %d%%", text, names[a], percent(mix[a]));
  }
  return text;
}

static void run(const AvJson *input, AvTracer *t) {
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  const char *const *names = av_as_strs(av_get(input, "actions"));
  const AvJson *rows = av_get(input, "payoff");
  const int **payoff_rows = AV_NEW(const int *, av_len(rows));
  for (int a = 0; a < av_len(rows); a++) payoff_rows[a] = av_as_ints(av_at(rows, a));
  Payoff payoff = payoff_rows;
  const int n = av_len(av_get(input, "actions"));
  const bool learns = av_is_null(av_get(input, "opponent"));  // player 2 learns too; otherwise it plays a fixed mix
  const int learners = learns ? 2 : 1;
  const int *weights = NULL;
  double *fixed = NULL;
  if (!learns) {
    weights = av_as_ints(av_get(input, "opponent"));
    const int count = av_len(av_get(input, "opponent"));
    int total = 0;
    for (int k = 0; k < count; k++) total += weights[k];
    fixed = AV_NEW(double, count);
    for (int k = 0; k < count; k++) fixed[k] = (double)weights[k] / total;
  }
  Learner *players = AV_NEW(Learner, learners);
  for (int p = 0; p < learners; p++) players[p] = new_learner(n);
  Board board = new_board(t, names, n, learners);
  av_legend(t, "done", "Best reply");
  av_legend(t, "target", "Played this round");

  if (learns) {
    const double *target = equilibrium(payoff, n);
    bool same = true;
    for (int a = 1; target != NULL && a < n; a++) {
      if (fabs(target[a] - target[0]) > 1e-9) same = false;
    }
    if (target != NULL && same) {
      av_plot_reference(board.chart, "equilibrium, every action", target[0]);
    } else {
      for (int a = 0; target != NULL && a < n; a++) {
        av_plot_reference(board.chart, av_format("%s at equilibrium", names[a]), target[a]);
      }
    }
    av_note(t, "Both players start with no regrets and play uniformly at random");
  } else {
    av_notef(t, "Player 2 does not learn: it always plays %s", mix_text(names, n, fixed));
  }

  const int rounds = (int)av_get_int(input, "rounds");
  const int detail = (int)av_get_int(input, "detail");
  const int every = (int)av_get_int(input, "every");
  const int board_every = (int)av_get_int(input, "board_every");
  double **strategies = AV_NEW(double *, learners);
  for (int r = 1; r <= rounds; r++) {
    for (int p = 0; p < learners; p++) strategies[p] = strategy(&players[p]);
    const int first = choose(&players[0], &prng);
    const int second = learns ? choose(&players[1], &prng) : fixed_choice(&prng, weights, n);
    const int f = first;
    const int s = second;
    // Regret of each action: what it would have won against what the other player did, minus what was won.
    for (int a = 0; a < n; a++) players[0].regrets[a] += payoff[a][s] - payoff[f][s];
    if (learns) {
      for (int b = 0; b < n; b++) players[1].regrets[b] += payoff[f][s] - payoff[f][b];
    }
    for (int p = 0; p < learners; p++) {
      for (int a = 0; a < n; a++) players[p].strategy_sum[a] += strategies[p][a];
    }
    if (r <= detail) {
      av_notef(t, "Round %d: player 1 plays %s, player 2 plays %s; player 1 wins %d", r, names[f], names[s],
               payoff[f][s]);
      av_grid_mark(board.table, 0, first, "target");
      av_grid_mark(board.table, 2, second, "target");
      show(&board, players, learners, fixed, r);
      av_grid_mark(board.table, 0, first, "idle");
      av_grid_mark(board.table, 2, second, "idle");
    } else if (r % board_every == 0 || r == rounds) {
      show(&board, players, learners, fixed, r);
    } else if (r % every == 0) {
      plot(&board, players, r);
    }
    if (r == detail) {
      av_notef(t, "From here on the chart gets a point every %d rounds, and the regrets and table are shown every %d",
               every, board_every);
    }
  }

  const double *average = average_of(&players[0], rounds);
  if (!learns) {
    int best = 0;
    double best_value = 0.0;
    for (int a = 0; a < n; a++) {
      double value = 0.0;
      for (int b = 0; b < n; b++) {
        value += fixed[b] * payoff[a][b];
      }
      if (a == 0 || value > best_value) {
        best = a;
        best_value = value;
      }
    }
    av_grid_mark(board.table, 1, best, "done");
    av_notef(t,
             "Against this fixed mix the best reply is %s; regret matching plays it %d%% of the time on average, and "
             "the regrets of the other actions keep falling",
             names[best], percent(average[best]));
  } else {
    const char *shares = mix_text(names, n, average);
    const double *balance = equilibrium(payoff, n);
    int gap = 0;
    for (int a = 0; balance != NULL && a < n; a++) {
      const int off = percent(average[a]) - percent(balance[a]);
      const int size = off >= 0 ? off : -off;
      if (gap < size) gap = size;
    }
    if (balance != NULL && gap <= 5) {
      av_notef(t,
               "After %d rounds player 1's average strategy is %s; the equilibrium is %s. The strategy of the moment "
               "still swings from one action to another",
               rounds, shares, mix_text(names, n, balance));
    } else {
      av_notef(t,
               "After %d rounds player 1's average strategy is %s; the strategy of the moment still swings from one "
               "action to another",
               rounds, shares);
    }
  }
}

ALGOVIZ_TOPIC("game-search/regret-matching", run);
