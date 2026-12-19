// Elementary cellular automata: a row of cells, each next state looked up from its three-cell neighbourhood.
//
// A neighbourhood of three cells, each 0 or 1, is one of eight patterns, 111 down to 000. The rule
// number, written in binary, lists the new state for each pattern: bit k is the new state for the
// pattern whose value is k. Every generation is one row, and the rows fill the grid downwards.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "algoviz/topic.h"

static const char *const PATTERNS[] = {"111", "110", "101", "100", "011", "010", "001", "000"};

// The rule written out as a table: under each pattern, the state it produces.
static AvGrid *rule_table(AvTracer *t, int rule) {
  const char *labels[] = {av_format("rule %d", rule)};
  AvGrid *table = av_table(t, "rule", labels, 1, PATTERNS, 8);
  for (int k = 0; k < 8; k++) {
    av_grid_set(table, 0, k, (rule >> (7 - k)) & 1);
  }
  return table;
}

// A live cell holds 1 and is coloured; a dead cell is left empty.
static void show_live(AvGrid *world, int r, int c) {
  av_grid_set(world, r, c, 1);
  av_grid_mark(world, r, c, "done");
}

// The state of cell c of the previous row, which is row r - 1 of the grid. Off the ends: 0, or wrap around.
static int cell_above(AvGrid *world, const int *row, int cols, int r, int c, bool wrap) {
  if (wrap) {
    c = (c + cols) % cols;
  } else if (c < 0 || c >= cols) {
    return 0;
  }
  av_grid_get(world, r - 1, c);
  return row[c];
}

// Compute row r of the grid from row r - 1, which is `row`.
static int *next_row(AvGrid *world, AvGrid *table, const int *row, int cols, int r, bool wrap) {
  int *next = AV_NEW(int, cols > 0 ? cols : 1);
  for (int c = 0; c < cols; c++) {
    const int left = cell_above(world, row, cols, r, c - 1, wrap);
    const int centre = cell_above(world, row, cols, r, c, wrap);
    const int right = cell_above(world, row, cols, r, c + 1, wrap);
    const int pattern = 4 * left + 2 * centre + right;
    next[c] = av_grid_get(table, 0, 7 - pattern);
    if (next[c] == 1) {
      show_live(world, r, c);
    }
  }
  return next;
}

// Fill the grid row by row. Rows after the first `detailed_rows` are computed without showing each lookup.
static int **automaton(AvGrid *world, AvGrid *table, AvTracer *t, int *first, int cols, bool wrap,
                       int detailed_rows) {
  const int nrows = av_grid_rows(world);
  int **rows = AV_NEW(int *, nrows > 0 ? nrows : 1);
  rows[0] = first;
  for (int c = 0; c < cols; c++) {
    if (first[c] == 1) {
      show_live(world, 0, c);
    }
  }
  for (int r = 1; r < nrows; r++) {
    const bool detailed = r <= detailed_rows;
    if (r == detailed_rows + 1) {
      av_note(t, "Skipping ahead: each further row is worked out the same way, and only its result is shown.");
    }
    if (!detailed) {
      av_pause(t);
    }
    rows[r] = next_row(world, table, rows[r - 1], cols, r, wrap);
    if (!detailed) {
      av_resume(t);
      for (int c = 0; c < cols; c++) {
        if (rows[r][c] == 1) {
          show_live(world, r, c);
        }
      }
    }
    av_set(t, "generation", av_int(r));
  }
  return rows;
}

// The live cells drawn as O in the input's first row or, given a seed, each cell live with the given chance.
static int *first_row(const AvJson *input, int cols) {
  int *first = AV_NEW(int, cols > 0 ? cols : 1);
  if (av_has(input, "seed")) {
    AvPrng prng = av_prng((uint64_t)av_get_int(input, "seed"));
    const int percent = (int)av_get_int(input, "percent");
    for (int c = 0; c < cols; c++) {
      first[c] = av_prng_next_int(&prng, 100) < percent ? 1 : 0;
    }
    return first;
  }
  const char *line = av_at_str(av_get(av_get(input, "world"), "cells"), 0);
  if ((int)strlen(line) < cols) av_fail("the first row is shorter than %d cells", cols);
  for (int c = 0; c < cols; c++) {
    first[c] = line[c] == 'O' ? 1 : 0;
  }
  return first;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *world = av_grid(t, "world", av_get(input, "world"));
  AvGrid *table = rule_table(t, (int)av_get_int(input, "rule"));
  automaton(world, table, t, first_row(input, av_grid_cols(world)), av_grid_cols(world), av_get_bool(input, "wrap"),
            (int)av_get_int(input, "detailed_rows"));
}

ALGOVIZ_TOPIC("simulation/elementary-cellular-automaton", run);
