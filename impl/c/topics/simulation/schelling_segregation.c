// Schelling's segregation model: mild preferences of individuals add up to a sharply divided town.
//
// Agents of two groups live on a grid with some empty cells. An agent is content if at least a given share of its
// occupied neighbours (the up to eight cells around it) belong to its own group, and an agent with no neighbours is
// content. In every round each agent that is not content moves to an empty cell chosen at random. Rounds go on until
// everyone is content or the rounds run out. Even agents who would happily be in a minority end up in large
// single-group neighbourhoods.
#include "algoviz/topic.h"

enum { EMPTY = 0 };
static const int AROUND[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};

// An n-by-n town, row by row.
typedef struct {
  int *cells;
  int n;
} Town;

#define AT(town, r, c) ((town)->cells[(r) * (town)->n + (c)])

typedef struct {
  int r;
  int c;
} Cell;

// The mark of each group.
static const char *state(int group) { return group == 1 ? "visited" : "active"; }

// How many of the occupied cells around (r, c) hold the same group as (r, c), and how many are occupied.
static void neighbours(const Town *town, int r, int c, int *same_out, int *occupied_out) {
  const int n = town->n;
  int same = 0;
  int occupied = 0;
  for (int s = 0; s < 8; s++) {
    const int nr = r + AROUND[s][0];
    const int nc = c + AROUND[s][1];
    if (nr >= 0 && nr < n && nc >= 0 && nc < n && AT(town, nr, nc) != EMPTY) {
      occupied++;
      if (AT(town, nr, nc) == AT(town, r, c)) same++;
    }
  }
  *same_out = same;
  *occupied_out = occupied;
}

// At least `similar` percent of the agent's neighbours are like it (in whole numbers: no rounding).
static bool content(const Town *town, int r, int c, int similar) {
  int same, occupied;
  neighbours(town, r, c, &same, &occupied);
  return same * 100 >= similar * occupied;
}

// The percentage of all agents' neighbours that belong to the agent's own group.
static double similarity(const Town *town) {
  const int n = town->n;
  int same_total = 0;
  int occupied_total = 0;
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (AT(town, r, c) != EMPTY) {
        int same, occupied;
        neighbours(town, r, c, &same, &occupied);
        same_total += same;
        occupied_total += occupied;
      }
    }
  }
  return occupied_total > 0 ? 100.0 * same_total / occupied_total : 100.0;
}

// Visit the agents in reading order, as they stood when the round began; move each one that is not content to a
// random empty cell. Returns the number of moves.
static int one_round(AvGrid *grid, Town *town, int similar, AvPrng *prng) {
  const int n = town->n;
  AV_VEC(Cell) agents = {0};
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (AT(town, r, c) != EMPTY) av_push(&agents, (Cell){r, c});
    }
  }
  int moves = 0;
  AV_VEC(Cell) empties = {0};
  for (int k = 0; k < agents.len; k++) {
    const int r = agents.items[k].r;
    const int c = agents.items[k].c;
    if (content(town, r, c, similar)) continue;
    empties.len = 0;
    for (int er = 0; er < n; er++) {
      for (int ec = 0; ec < n; ec++) {
        if (AT(town, er, ec) == EMPTY) av_push(&empties, (Cell){er, ec});
      }
    }
    const Cell to = empties.items[av_prng_next_int(prng, empties.len)];
    const int group = AT(town, r, c);
    av_grid_mark(grid, r, c, "target");
    AT(town, to.r, to.c) = group;
    AT(town, r, c) = EMPTY;
    av_grid_mark(grid, r, c, "idle");
    av_grid_mark(grid, to.r, to.c, state(group));
    moves++;
  }
  return moves;
}

// Run rounds until nobody moves or `rounds` have passed. Returns the number of rounds that had moves.
static int schelling(AvGrid *grid, AvPlot *chart, AvTracer *t, Town *town, int similar, int rounds, AvPrng *prng) {
  int agents = 0;
  for (int k = 0; k < town->n * town->n; k++) agents += town->cells[k] != EMPTY ? 1 : 0;
  av_plot_add(chart, "similar neighbours", 0, similarity(town));
  for (int number = 1; number <= rounds; number++) {
    av_set(t, "round", av_int(number));
    const int moves = one_round(grid, town, similar, prng);
    av_plot_add(chart, "similar neighbours", number, similarity(town));
    av_plot_add(chart, "agents moving", number, agents > 0 ? 100.0 * moves / agents : 0.0);
    if (moves == 0) {
      av_note(t, "Every agent is content: nobody moves any more.");
      return number - 1;
    }
  }
  return rounds;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "visited", "Blue group");
  av_legend(t, "active", "Orange group");
  av_legend(t, "target", "Not content: moving");
  const int n = (int)av_get_int(input, "size");
  const int blue = (int)av_get_int(input, "blue");
  const int orange = (int)av_get_int(input, "orange");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Town town = {AV_NEW(int, n * n), n};
  int k = 0;
  for (int i = 0; i < blue; i++) town.cells[k++] = 1;
  for (int i = 0; i < orange; i++) town.cells[k++] = 2;
  for (int i = 0; i < n * n - blue - orange; i++) town.cells[k++] = EMPTY;
  av_prng_shuffle(&prng, town.cells, n * n);
  AvJson *spec = av_json_object();
  AvJson *lines = av_json_put(spec, "cells", av_json(av_json_array()));
  char *line = AV_NEW(char, n + 1);
  memset(line, '.', (size_t)n);
  for (int r = 0; r < n; r++) av_json_push(lines, av_str(line));
  AvGrid *grid = av_grid(t, "town", spec);
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      if (AT(&town, r, c) != EMPTY) av_grid_mark(grid, r, c, state(AT(&town, r, c)));
    }
  }
  const char *series[] = {"similar neighbours", "agents moving"};
  AvPlot *chart = av_plot(t, "segregation", series, 2, "round", "percent");
  const int similar = (int)av_get_int(input, "similar");
  av_set(t, "wants alike (%)", av_int(similar));
  schelling(grid, chart, t, &town, similar, (int)av_get_int(input, "rounds"), &prng);
}

ALGOVIZ_TOPIC("simulation/schelling-segregation", run);
