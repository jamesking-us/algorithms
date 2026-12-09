// N-Queens: place n queens on an n-by-n board so that no two attack each other, by backtracking.
#include <cstdlib>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Does a queen in an earlier row share this square's column or one of its diagonals?
bool attacked(const std::vector<int>& queens, int row, int col) {
  for (int r = 0; r < static_cast<int>(queens.size()); r++) {
    if (queens[r] == col || std::abs(queens[r] - col) == row - r) {
      return true;
    }
  }
  return false;
}

// Put a queen in this row and in every row below it. Return false if that cannot be done.
bool place(TracedGrid& board, Tracer& t, std::vector<int>& queens, int row) {
  t.enter("place", {{"row", row}});
  const int n = board.rows();
  if (row == n) {
    t.exit();
    return true;  // every row has its queen
  }
  for (int col = 0; col < n; col++) {
    if (attacked(queens, row, col)) {
      board.mark(row, col, "rejected");
      continue;
    }
    queens.push_back(col);
    board.set(row, col, 1);
    board.mark(row, col, "active");
    if (place(board, t, queens, row + 1)) {
      t.exit();
      return true;
    }
    queens.pop_back();  // backtrack: the rows below cannot be completed with a queen here
    board.set(row, col, 0);
    board.mark(row, col, "rejected");
  }
  for (int col = 0; col < n; col++) {
    board.mark(row, col, "idle");  // the row is exhausted: wipe it before going back up
  }
  t.exit();
  return false;
}

// Return the column of the queen in each row for the first solution found, or an empty list if there is none.
std::vector<int> n_queens(int n, Tracer& t) {
  std::vector<std::string> rows;
  std::vector<std::string> cols;
  for (int k = 0; k < n; k++) {
    rows.push_back(std::to_string(k + 1));
    cols.emplace_back(1, static_cast<char>('a' + k));
  }
  TracedGrid board = t.table("board", rows, cols);
  std::vector<int> queens;  // queens[r] is the column of the queen in row r
  if (place(board, t, queens, 0)) {
    for (int row = 0; row < n; row++) {
      board.mark(row, queens[row], "done");
    }
  } else {
    t.note("Every square of the first row has been tried: the queens do not fit");
  }
  return queens;
}

void run(const Json& input, Tracer& t) {
  n_queens(static_cast<int>(input["n"].as_int()), t);
}

ALGOVIZ_TOPIC("recursion/n-queens", run)

}  // namespace
