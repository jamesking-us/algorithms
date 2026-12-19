// The Viterbi algorithm: the most likely sequence of hidden states behind a sequence of observations.
#include "algoviz/topic.h"

// The cheapest sequence of states and what it costs.
typedef struct {
  int cost;
  int *path;
} Decoding;

// Return the cost of the cheapest sequence of states that explains the observations, and that sequence.
//
// Every number in the model is a cost: the negative logarithm of a probability, scaled and rounded to a
// whole number. Adding costs multiplies probabilities, so the cheapest sequence is the most likely one.
// start[s] is the cost of beginning in state s, transition[r][s] of moving from r to s, and emission[s][o]
// of seeing symbol o while in state s. There must be at least one observation.
static Decoding viterbi(const char *const *states, int n, const char *const *symbols, const int *start,
                        int *const *transition, int *const *emission, const int *observations, int steps,
                        AvTracer *t) {
  const char *seen = "";
  const char **row_labels = AV_NEW(const char *, n);
  const char **col_labels = AV_NEW(const char *, steps);
  for (int k = 0; k < steps; k++) {
    const int o = observations[k];
    seen = av_format("%s%s%s", seen, seen[0] == '\0' ? "" : " ", symbols[o]);
    col_labels[k] = av_format("%.1s", symbols[o]);
  }
  av_set(t, "observations", av_str(seen));
  for (int s = 0; s < n; s++) {
    row_labels[s] = av_format("%d %.1s", s, states[s]);  // tiles are narrow: a number and an initial
  }
  AvGrid *cost = av_table(t, "cost", row_labels, n, col_labels, steps);  // cost[s][k]: the cheapest way to be in state s at step k
  AvGrid *source = av_table(t, "from", row_labels, n, col_labels, steps);  // from[s][k]: the state before s on that cheapest way
  for (int s = 0; s < n; s++) {
    av_grid_set(cost, s, 0, start[s] + emission[s][observations[0]]);
  }

  for (int k = 1; k < steps; k++) {
    for (int s = 0; s < n; s++) {
      int best = -1, best_from = 0;
      for (int r = 0; r < n; r++) {  // the cheapest way to arrive in s: through which state r?
        const int arrive = av_grid_get(cost, r, k - 1) + transition[r][s];
        if (best == -1 || arrive < best) {  // on a tie the earlier state stays
          best = arrive;
          best_from = r;
        }
      }
      av_grid_set(cost, s, k, best + emission[s][observations[k]]);
      av_grid_set(source, s, k, best_from);
    }
  }

  // The cheapest cell of the last column ends the best sequence.
  int last = 0;
  int total = av_grid_get(cost, 0, steps - 1);
  for (int s = 1; s < n; s++) {
    const int ending = av_grid_get(cost, s, steps - 1);
    if (ending < total) {
      last = s;
      total = ending;
    }
  }
  av_set(t, "total cost", av_int(total));

  // Walk back along the from-table: each cell names the state before it.
  int *path = AV_NEW(int, steps);
  int state = last;
  for (int k = steps - 1; k >= 0; k--) {
    path[k] = state;
    av_grid_mark(cost, state, k, "path");
    if (k > 0) {
      state = av_grid_get(source, state, k);
    }
  }
  const char *names = "";
  for (int k = 0; k < steps; k++) {
    names = av_format("%s%s%s", names, names[0] == '\0' ? "" : " ", states[path[k]]);
  }
  av_set(t, "states", av_str(names));
  return (Decoding){total, path};
}

static int **matrix(const AvJson *rows) {
  int **out = AV_NEW(int *, av_len(rows));
  for (int r = 0; r < av_len(rows); r++) out[r] = av_as_ints(av_at(rows, r));
  return out;
}

static void run(const AvJson *input, AvTracer *t) {
  const AvJson *states = av_get(input, "states");
  const AvJson *observations = av_get(input, "observations");
  viterbi(av_as_strs(states), av_len(states), av_as_strs(av_get(input, "symbols")), av_as_ints(av_get(input, "start")),
          matrix(av_get(input, "transition")), matrix(av_get(input, "emission")), av_as_ints(observations),
          av_len(observations), t);
}

ALGOVIZ_TOPIC("dynamic-programming/viterbi", run);
