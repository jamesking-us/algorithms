// Sudoku solver: fill the empty cells one at a time, backtracking when a cell has no digit left.
#include "algoviz/topic.h"

// The first empty cell numbered start or above, or the number of cells if there is none.
static int next_empty(const AvGrid *grid, int start) {
  int cell = start;
  while (cell < av_grid_size(grid) && av_grid_value(grid, av_grid_row(grid, cell), av_grid_col(grid, cell)) != 0) {
    cell++;
  }
  return cell;
}

// Is the digit absent from this cell's row, column and box?
static bool allowed(const AvGrid *grid, int r, int c, int digit) {
  const int n = av_grid_rows(grid);
  const int box = n == 4 ? 2 : 3;
  const int top = r - r % box;
  const int left = c - c % box;
  for (int k = 0; k < n; k++) {
    if (av_grid_value(grid, r, k) == digit || av_grid_value(grid, k, c) == digit) {
      return false;
    }
    if (av_grid_value(grid, top + k / box, left + k % box) == digit) {
      return false;
    }
  }
  return true;
}

// Fill the empty cells numbered start and above, in reading order.
static bool solve(AvGrid *grid, AvTracer *t, int start) {
  int cell = next_empty(grid, start);
  if (cell == av_grid_size(grid)) {
    return true;  // no empty cell is left
  }
  int r = av_grid_row(grid, cell);
  int c = av_grid_col(grid, cell);
  av_enter_with(t, "solve", {"r", av_int(r)}, {"c", av_int(c)});
  av_grid_mark(grid, r, c, "active");
  for (int digit = 1; digit <= av_grid_rows(grid); digit++) {
    if (allowed(grid, r, c, digit)) {
      av_grid_set(grid, r, c, digit);
      if (solve(grid, t, cell + 1)) {
        av_grid_mark(grid, r, c, "done");
        av_exit(t);
        return true;
      }
      av_grid_set(grid, r, c, 0);  // backtrack: the cells after this one cannot be filled
    }
  }
  av_grid_mark(grid, r, c, "idle");
  av_exit(t);
  return false;
}

// Fill every empty cell (value 0) of a 4x4 or 9x9 puzzle in place. Return false if it has no solution.
static bool solve_sudoku(AvGrid *grid, AvTracer *t) {
  for (int cell = 0; cell < av_grid_size(grid); cell++) {
    if (av_grid_value(grid, av_grid_row(grid, cell), av_grid_col(grid, cell)) != 0) {
      av_grid_mark_cell(grid, cell, "done");  // a given digit: it never changes
    }
  }
  bool solved = solve(grid, t, 0);
  if (!solved) {
    av_note(t, "Every digit has been tried in the first empty cell: the puzzle has no solution");
  }
  return solved;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *grid = av_grid(t, "grid", av_get(input, "grid"));
  solve_sudoku(grid, t);
}

ALGOVIZ_TOPIC("recursion/sudoku-solver", run);
