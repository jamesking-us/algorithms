// Maximal square: the largest square of 1s in a 0/1 matrix, from the squares that end one step up and left.
#include <algorithm>
#include <string>
#include <tuple>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return (side, row, col): the side of a largest all-1 square and the cell at its bottom-right corner.
std::tuple<int, int, int> maximal_square(TracedGrid& matrix, Tracer& t) {
  const int rows = matrix.rows();
  const int cols = matrix.cols();
  std::vector<std::string> row_labels;
  std::vector<std::string> col_labels;
  for (int r = 0; r < rows; r++) row_labels.push_back(std::to_string(r));
  for (int c = 0; c < cols; c++) col_labels.push_back(std::to_string(c));
  TracedGrid side = t.table("side", row_labels, col_labels);
  int best = 0;
  int best_r = -1;
  int best_c = -1;
  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      if (matrix.get(r, c) == 0) {
        side.set(r, c, 0);  // no square can end on a 0
        continue;
      }
      if (r == 0 || c == 0) {
        side.set(r, c, 1);  // on the top or left edge only the 1 by 1 square fits
      } else {
        int up = side.get(r - 1, c);
        int left = side.get(r, c - 1);
        int diagonal = side.get(r - 1, c - 1);
        // The square ending here is one bigger than the smallest of the three it overlaps.
        side.set(r, c, 1 + std::min({up, left, diagonal}));
      }
      if (side.value(r, c) > best) {
        best = side.value(r, c);
        best_r = r;
        best_c = c;
        t.set("largest side", best);
      }
    }
  }

  if (best == 0) {
    t.note("The matrix holds no 1: there is no square");
    return {0, -1, -1};
  }
  side.mark(best_r, best_c, "done");
  for (int r = best_r - best + 1; r <= best_r; r++) {
    for (int c = best_c - best + 1; c <= best_c; c++) {
      matrix.mark(r, c, "path");
    }
  }
  return {best, best_r, best_c};
}

void run(const Json& input, Tracer& t) {
  TracedGrid matrix = t.grid("matrix", input["matrix"]);
  maximal_square(matrix, t);
}

ALGOVIZ_TOPIC("dynamic-programming/maximal-square", run)

}  // namespace
