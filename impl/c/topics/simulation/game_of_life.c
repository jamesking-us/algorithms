// Conway's Game of Life: every cell lives or dies by counting its eight neighbours, all at once.
//
// A live cell with two or three live neighbours survives; a dead cell with exactly three comes
// alive; every other cell is dead in the next generation. Each generation is computed from a copy
// of the one before, so no cell sees a neighbour that has already changed.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "algoviz/topic.h"

// A board of rows * cols cells, row by row: alive[r * cols + c].
typedef struct {
  int rows;
  int cols;
  bool *alive;
} Board;

static const int OFFSETS[8][2] = {{-1, -1}, {-1, 0}, {-1, 1}, {0, -1}, {0, 1}, {1, -1}, {1, 0}, {1, 1}};

static Board new_board(int rows, int cols) {
  return (Board){rows, cols, AV_NEW(bool, rows * cols > 0 ? rows * cols : 1)};
}

static bool at(Board b, int r, int c) { return b.alive[r * b.cols + c]; }

// How many of the eight cells around (r, c) are alive. With `wrap` the board is a torus.
static int live_neighbours(Board alive, int r, int c, bool wrap) {
  const int rows = alive.rows;
  const int cols = alive.cols;
  int count = 0;
  for (int k = 0; k < 8; k++) {
    int nr = r + OFFSETS[k][0];
    int nc = c + OFFSETS[k][1];
    if (wrap) {
      nr = (nr + rows) % rows;
      nc = (nc + cols) % cols;
    } else if (nr < 0 || nr >= rows || nc < 0 || nc >= cols) {
      continue;  // off the edge of a bounded board: always dead
    }
    if (at(alive, nr, nc)) {
      count++;
    }
  }
  return count;
}

// One generation. Returns the new board; `alive` is the old one and is only read.
static Board step(AvGrid *board, Board alive, bool wrap) {
  const int rows = alive.rows;
  const int cols = alive.cols;
  Board after = new_board(rows, cols);
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      const int n = live_neighbours(alive, r, c, wrap);
      after.alive[r * cols + c] = n == 3 || (at(alive, r, c) && n == 2);
      if (at(after, r, c) && !at(alive, r, c)) {
        av_grid_mark(board, r, c, "frontier");  // will be born
      } else if (at(alive, r, c) && !at(after, r, c)) {
        av_grid_mark(board, r, c, "rejected");  // will die
      }
    }
  }
  // Only now, with every decision taken, does the board change.
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      if (at(after, r, c) && !at(alive, r, c)) {
        av_grid_mark(board, r, c, "done");
      } else if (at(alive, r, c) && !at(after, r, c)) {
        av_grid_mark(board, r, c, "idle");
      }
    }
  }
  return after;
}

static int population(Board alive) {
  int count = 0;
  for (int k = 0; k < alive.rows * alive.cols; k++) {
    if (alive.alive[k]) {
      count++;
    }
  }
  return count;
}

static bool same(Board a, Board b) {
  return a.rows == b.rows && a.cols == b.cols && memcmp(a.alive, b.alive, (size_t)(a.rows * a.cols) * sizeof(bool)) == 0;
}

// Run until `generations` have passed or the board stops changing. Returns the generation reached.
static int game_of_life(AvGrid *board, AvPlot *chart, AvTracer *t, Board alive, bool wrap, int generations) {
  for (int r = 0; r < av_grid_rows(board); r++) {
    for (int c = 0; c < av_grid_cols(board); c++) {
      if (at(alive, r, c)) {
        av_grid_mark(board, r, c, "done");
      }
    }
  }
  int generation = 0;
  av_set(t, "generation", av_int(generation));
  av_set(t, "population", av_int(population(alive)));
  av_plot_add(chart, "population", generation, population(alive));
  while (generation < generations) {
    Board after = step(board, alive, wrap);
    generation++;
    av_set(t, "generation", av_int(generation));
    av_set(t, "population", av_int(population(after)));
    av_plot_add(chart, "population", generation, population(after));
    if (same(after, alive)) {
      av_note(t, "Nothing changed: the board has settled into a still life.");
      return generation;
    }
    alive = after;
  }
  return generation;
}

// The cells drawn as O in the input, or, given a seed, a random soup in which each cell is alive with the given chance.
static Board starting_board(const AvJson *input, int rows, int cols) {
  Board alive = new_board(rows, cols);
  if (av_has(input, "seed")) {
    AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
    const int percent = (int)av_get_int(input, "percent");
    for (int r = 0; r < rows; r++) {
      for (int c = 0; c < cols; c++) {
        alive.alive[r * cols + c] = av_prng_next_int(&prng, 100) < percent;
      }
    }
    return alive;
  }
  const AvJson *cells = av_get(av_get(input, "board"), "cells");
  for (int r = 0; r < rows; r++) {
    const char *line = av_at_str(cells, r);
    if ((int)strlen(line) < cols) av_fail("board row %d is shorter than %d cells", r, cols);
    for (int c = 0; c < cols; c++) {
      alive.alive[r * cols + c] = line[c] == 'O';
    }
  }
  return alive;
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "done", "Alive");
  av_legend(t, "frontier", "Being born");
  av_legend(t, "rejected", "Dying");
  AvGrid *board = av_grid(t, "board", av_get(input, "board"));
  static const char *const series[] = {"population"};
  AvPlot *chart = av_plot(t, "population", series, 1, "generation", "cells alive");
  Board alive = starting_board(input, av_grid_rows(board), av_grid_cols(board));
  game_of_life(board, chart, t, alive, av_get_bool(input, "wrap"), (int)av_get_int(input, "generations"));
}

ALGOVIZ_TOPIC("simulation/game-of-life", run);
