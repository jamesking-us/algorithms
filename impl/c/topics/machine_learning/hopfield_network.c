// Hopfield network: store a few binary pictures in the weights between every pair of units, then recall one from a damaged copy.
//
// Each unit is +1 or -1. Hebbian storage sets the weight between units i and j to the sum, over the stored
// patterns, of x_i * x_j: units that agree in the patterns excite each other, units that disagree inhibit
// each other. (Textbooks often divide by the number of units; that changes no sign, so no decision.)
// Recall updates one unit at a time, in a random order: the unit takes the sign of its input, the weighted
// sum of all the others. Each such update can only lower the energy E = -1/2 * sum of w_ij * s_i * s_j, so
// the state slides downhill until no unit wants to change.
#include "algoviz/topic.h"

static const char *state_of(int unit) { return unit == 1 ? "frontier" : "visited"; }  // on, off

// Hebbian learning: w_ij is the sum over the patterns of x_i * x_j, and no unit connects to itself.
// weights is units x units, row-major.
static int *store(int **patterns, int count, int units) {
  int *weights = AV_NEW(int, units * units);
  for (int i = 0; i < units; i++) {
    for (int j = 0; j < units; j++) {
      if (i != j) {
        int total = 0;
        for (int p = 0; p < count; p++) total += patterns[p][i] * patterns[p][j];
        weights[i * units + j] = total;
      }
    }
  }
  return weights;
}

// The input to unit i: the weighted sum of every other unit's state.
static int field(const int *weights, const int *state, int units, int i) {
  int total = 0;
  for (int j = 0; j < units; j++) total += weights[i * units + j] * state[j];
  return total;
}

// E = -1/2 * sum over i and j of w_ij * s_i * s_j. Stored patterns sit at the bottom of valleys.
static int energy(const int *weights, const int *state, int units) {
  int total = 0;
  for (int i = 0; i < units; i++) total += state[i] * field(weights, state, units, i);
  return -total / 2;  // the sum counts every pair twice, so it is even
}

// Update units one at a time until a whole sweep changes nothing. Returns the number of sweeps made.
static int recall(const int *weights, int *state, int units, AvGrid *picture, AvPlot *chart, AvTracer *t,
                  int max_sweeps, AvPrng *prng) {
  const int cols = av_grid_cols(picture);
  int updates = 0;
  int *order = AV_NEW(int, units);
  for (int sweep = 1; sweep <= max_sweeps; sweep++) {
    av_set(t, "sweep", av_int(sweep));
    for (int i = 0; i < units; i++) order[i] = i;
    av_prng_shuffle(prng, order, units);  // asynchronous: a fresh random order every sweep
    int flips = 0;
    for (int k = 0; k < units; k++) {
      const int i = order[k];
      av_grid_get(picture, i / cols, i % cols);
      const int h = field(weights, state, units, i);
      int wanted = state[i];
      if (h > 0) {
        wanted = 1;
      } else if (h < 0) {
        wanted = -1;  // an input of exactly 0 leaves the unit as it is
      }
      updates++;
      if (wanted != state[i]) {
        state[i] = wanted;
        av_grid_mark(picture, i / cols, i % cols, state_of(wanted));
        flips++;
        av_plot_add(chart, "energy", updates, energy(weights, state, units));
      }
    }
    av_set(t, "flips", av_int(flips));
    if (flips == 0) {
      av_note(t, "A whole sweep changed nothing: the state is a minimum of the energy");
      return sweep;
    }
  }
  return max_sweeps;
}

// A picture of '#' (on, +1) and '.' (off, -1), read row by row.
static int *to_units(const AvJson *rows) {
  AvInts units = {0};
  for (int r = 0; r < av_len(rows); r++) {
    for (const char *ch = av_at_str(rows, r); *ch; ch++) av_push(&units, *ch == '#' ? 1 : -1);
  }
  return units.items;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "frontier", "On (+1)");
  av_legend(t, "visited", "Off (-1)");
  const AvJson *given = av_get(input, "patterns");
  const int count = av_len(given);
  int **patterns = AV_NEW(int *, count);
  for (int p = 0; p < count; p++) patterns[p] = to_units(av_at(given, p));
  const int rows = av_len(av_get(input, "start"));
  const int cols = (int)strlen(av_at_str(av_get(input, "start"), 0));
  AvJson *blank = av_json_object();
  AvJson *cells = av_json_put(blank, "cells", av_json(av_json_array()));
  char *dots = AV_NEW(char, cols + 1);
  memset(dots, '.', (size_t)cols);
  for (int r = 0; r < rows; r++) av_json_push(cells, av_str(dots));
  for (int p = 0; p < count; p++) {
    AvGrid *shown = av_grid(t, av_format("pattern %d", p + 1), blank);
    for (int i = 0; i < rows * cols; i++) {
      if (patterns[p][i] == 1) av_grid_mark(shown, i / cols, i % cols, state_of(1));
    }
  }
  const int units = rows * cols;
  const int *weights = store(patterns, count, units);
  av_notef(t, "Stored %d patterns: each weight is the sum of x_i * x_j over them", count);

  int *state = to_units(av_get(input, "start"));
  AvGrid *picture = av_grid(t, "state", blank);
  for (int i = 0; i < rows * cols; i++) av_grid_mark(picture, i / cols, i % cols, state_of(state[i]));
  const char *series[] = {"energy"};
  AvPlot *chart = av_plot(t, "energy", series, 1, "update", "energy");
  av_plot_add(chart, "energy", 0, energy(weights, state, units));
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  recall(weights, state, units, picture, chart, t, (int)av_get_int(input, "max_sweeps"), &prng);

  // Which stored pattern, if any, came back? A pattern's negative is a minimum too.
  for (int p = 0; p < count; p++) {
    int overlap = 0;
    for (int i = 0; i < units; i++) overlap += state[i] * patterns[p][i];
    av_set(t, av_format("overlap %d", p + 1), av_int(overlap));
    if (overlap == units) {
      av_notef(t, "Recalled pattern %d exactly", p + 1);
    } else if (overlap == -units) {
      av_notef(t, "Recalled the negative of pattern %d: flipping every unit leaves the energy unchanged", p + 1);
    }
  }
}

ALGOVIZ_TOPIC("machine-learning/hopfield-network", run);
