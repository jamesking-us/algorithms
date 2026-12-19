// The forest-fire model of Drossel and Schwabl: trees grow, lightning strikes, and fire spreads from tree to tree.
//
// Every cell is empty, a tree or burning, and all cells change at once, each generation computed from the one
// before: a burning cell burns out and is empty; a tree catches fire if a neighbour above, right, below or left
// of it is burning, and otherwise is struck by lightning with the small chance f; an empty cell grows a tree with
// chance p. Fires sweep through whole clusters of trees, so the forest never settles: it grows dense, burns in
// large fires and grows again.
#include "algoviz/topic.h"

enum { EMPTY = 0, TREE = 1, BURNING = 2 };
static const int STEPS[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};  // above, right, below, left

// The state of every cell, row by row.
typedef struct {
  int *cells;
  int rows;
  int cols;
} Cells;

#define CELL(f, r, c) ((f)->cells[(r) * (f)->cols + (c)])

// Whether a neighbour of (r, c) above, right, below or left of it is burning.
static bool burning_neighbour(const Cells *cells, int r, int c) {
  for (int s = 0; s < 4; s++) {
    const int nr = r + STEPS[s][0];
    const int nc = c + STEPS[s][1];
    if (nr >= 0 && nr < cells->rows && nc >= 0 && nc < cells->cols && CELL(cells, nr, nc) == BURNING) return true;
  }
  return false;
}

static Cells copy_cells(const Cells *cells) {
  Cells out = {AV_NEW(int, cells->rows * cells->cols), cells->rows, cells->cols};
  memcpy(out.cells, cells->cells, sizeof(int) * (size_t)(cells->rows * cells->cols));
  return out;
}

// One generation. `cells` is the old forest and is only read; returns the new one. The random draws are made in
// reading order: one for every tree with no burning neighbour, one for every empty cell.
static Cells next_generation(AvGrid *forest, const Cells *cells, double grow, double lightning, AvPrng *prng) {
  Cells after = copy_cells(cells);
  for (int r = 0; r < cells->rows; r++) {
    for (int c = 0; c < cells->cols; c++) {
      if (CELL(cells, r, c) == BURNING) {
        CELL(&after, r, c) = EMPTY;
        av_grid_mark(forest, r, c, "idle");
      } else if (CELL(cells, r, c) == TREE) {
        if (burning_neighbour(cells, r, c)) {
          CELL(&after, r, c) = BURNING;
          av_grid_mark(forest, r, c, "path");
        } else if (av_prng_next_double(prng) < lightning) {
          CELL(&after, r, c) = BURNING;
          av_grid_mark(forest, r, c, "frontier");
        }
      } else if (av_prng_next_double(prng) < grow) {
        CELL(&after, r, c) = TREE;
        av_grid_mark(forest, r, c, "done");
      }
    }
  }
  return after;
}

static int count(const Cells *cells, int state) {
  int total = 0;
  for (int k = 0; k < cells->rows * cells->cols; k++) total += cells->cells[k] == state ? 1 : 0;
  return total;
}

// Run for `generations` generations, or until nothing burns and nothing can grow or ignite.
static Cells forest_fire(AvGrid *forest, AvPlot *chart, AvTracer *t, Cells cells, double grow, double lightning,
                         int generations, AvPrng *prng) {
  av_plot_add(chart, "trees", 0, count(&cells, TREE));
  av_plot_add(chart, "burning", 0, count(&cells, BURNING));
  for (int generation = 1; generation <= generations; generation++) {
    cells = next_generation(forest, &cells, grow, lightning, prng);
    av_set(t, "generation", av_int(generation));
    av_plot_add(chart, "trees", generation, count(&cells, TREE));
    av_plot_add(chart, "burning", generation, count(&cells, BURNING));
    if (count(&cells, BURNING) == 0 && grow == 0 && lightning == 0) {
      av_note(t, "Nothing is burning and nothing can grow: the fire is out.");
      break;
    }
  }
  return cells;
}

// Trees on `density` percent of the cells, chosen at random, with fires at the cells listed in `fires`.
static Cells starting_forest(const AvJson *input, AvPrng *prng) {
  const int rows = (int)av_get_int(input, "rows");
  const int cols = (int)av_get_int(input, "cols");
  const int density = (int)av_get_int(input, "density");
  Cells cells = {AV_NEW(int, rows * cols), rows, cols};
  for (int k = 0; k < rows * cols; k++) cells.cells[k] = av_prng_next_int(prng, 100) < density ? TREE : EMPTY;
  if (av_has(input, "fires")) {
    const AvJson *fires = av_get(input, "fires");
    for (int k = 0; k < av_len(fires); k++) {
      CELL(&cells, (int)av_at_int(av_at(fires, k), 0), (int)av_at_int(av_at(fires, k), 1)) = BURNING;
    }
  }
  return cells;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Tree");
  av_legend(t, "path", "Burning");
  av_legend(t, "frontier", "Struck by lightning");
  AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
  Cells cells = starting_forest(input, &prng);
  const int rows = (int)av_get_int(input, "rows");
  const int cols = (int)av_get_int(input, "cols");
  AvJson *spec = av_json_object();
  AvJson *lines = av_json_put(spec, "cells", av_json(av_json_array()));
  char *line = AV_NEW(char, cols + 1);
  memset(line, '.', (size_t)cols);
  for (int r = 0; r < rows; r++) av_json_push(lines, av_str(line));
  AvGrid *forest = av_grid(t, "forest", spec);
  for (int r = 0; r < av_grid_rows(forest); r++) {
    for (int c = 0; c < av_grid_cols(forest); c++) {
      if (CELL(&cells, r, c) == TREE) {
        av_grid_mark(forest, r, c, "done");
      } else if (CELL(&cells, r, c) == BURNING) {
        av_grid_mark(forest, r, c, "path");
      }
    }
  }
  const char *series[] = {"trees", "burning"};
  AvPlot *chart = av_plot(t, "counts", series, 2, "generation", "cells");
  const double grow = av_get_real(input, "grow");
  const double lightning = av_get_real(input, "lightning");
  av_set(t, "p (grow)", av_real(grow));
  av_set(t, "f (lightning)", av_real(lightning));
  forest_fire(forest, chart, t, cells, grow, lightning, (int)av_get_int(input, "generations"), &prng);
}

ALGOVIZ_TOPIC("simulation/forest-fire-model", run);
