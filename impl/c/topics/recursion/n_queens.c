// N-Queens: place n queens on an n-by-n board so that no two attack each other, by backtracking.
#include "algoviz/topic.h"

// Does a queen in an earlier row share this square's column or one of its diagonals?
static bool attacked(const AvInts *queens, int row, int col) {
  for (int r = 0; r < queens->len; r++) {
    if (queens->items[r] == col || abs(queens->items[r] - col) == row - r) {
      return true;
    }
  }
  return false;
}

// Put a queen in this row and in every row below it. Return false if that cannot be done.
static bool place(AvGrid *board, AvTracer *t, AvInts *queens, int row) {
  av_enter_with(t, "place", {"row", av_int(row)});
  const int n = av_grid_rows(board);
  if (row == n) {
    av_exit(t);
    return true;  // every row has its queen
  }
  for (int col = 0; col < n; col++) {
    if (attacked(queens, row, col)) {
      av_grid_mark(board, row, col, "rejected");
      continue;
    }
    av_push(queens, col);
    av_grid_set(board, row, col, 1);
    av_grid_mark(board, row, col, "active");
    if (place(board, t, queens, row + 1)) {
      av_exit(t);
      return true;
    }
    queens->len--;  // backtrack: the rows below cannot be completed with a queen here
    av_grid_set(board, row, col, 0);
    av_grid_mark(board, row, col, "rejected");
  }
  for (int col = 0; col < n; col++) {
    av_grid_mark(board, row, col, "idle");  // the row is exhausted: wipe it before going back up
  }
  av_exit(t);
  return false;
}

// Return the column of the queen in each row for the first solution found, or an empty list if there is none.
static AvInts n_queens(int n, AvTracer *t) {
  const char **rows = AV_NEW(const char *, n);
  const char **cols = AV_NEW(const char *, n);
  for (int k = 0; k < n; k++) {
    rows[k] = av_format("%d", k + 1);
    cols[k] = av_format("%c", (char)('a' + k));
  }
  AvGrid *board = av_table(t, "board", rows, n, cols, n);
  AvInts queens = {0};  // queens[r] is the column of the queen in row r
  if (place(board, t, &queens, 0)) {
    for (int row = 0; row < n; row++) {
      av_grid_mark(board, row, queens.items[row], "done");
    }
  } else {
    av_note(t, "Every square of the first row has been tried: the queens do not fit");
  }
  return queens;
}

static void run(const AvJson *input, AvTracer *t) { n_queens((int)av_get_int(input, "n"), t); }

ALGOVIZ_TOPIC("recursion/n-queens", run);
