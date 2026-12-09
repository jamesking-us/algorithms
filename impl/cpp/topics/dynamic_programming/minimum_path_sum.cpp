// Minimum path sum: the cheapest way across a grid of costs, moving only right or down.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// The labels 0, 1, ..., count - 1.
std::vector<std::string> numbers(int count) {
  std::vector<std::string> out;
  for (int k = 0; k < count; k++) {
    out.push_back(std::to_string(k));
  }
  return out;
}

// Return the cells, as numbers, of a cheapest path from the top left corner to the bottom right one.
std::vector<int> minimum_path_sum(TracedGrid& cost, Tracer& t) {
  const int rows = cost.rows();
  const int cols = cost.cols();
  TracedGrid total = t.table("total", numbers(rows), numbers(cols));
  // total[r][c]: the cost of the cheapest path from the top left corner to (r, c), both ends included

  for (int r = 0; r < rows; r++) {
    for (int c = 0; c < cols; c++) {
      int here = cost.get(r, c);
      if (r == 0 && c == 0) {
        total.set(r, c, here);
      } else if (r == 0) {
        int left = total.get(r, c - 1);
        total.set(r, c, left + here);  // the top row is reached only from the left
      } else if (c == 0) {
        int above = total.get(r - 1, c);
        total.set(r, c, above + here);  // the left column is reached only from above
      } else {
        int above = total.get(r - 1, c);
        int left = total.get(r, c - 1);
        total.set(r, c, std::min(above, left) + here);
      }
    }
  }
  t.set("cheapest", total.value(rows - 1, cols - 1));

  // Walk back from the bottom right corner, each time to the cheaper of the cells above and to the left.
  std::vector<int> path;
  int r = rows - 1;
  int c = cols - 1;
  while (true) {
    total.mark(r, c, "path");
    cost.mark(r, c, "path");
    path.push_back(cost.cell(r, c));
    if (r == 0 && c == 0) {
      break;
    }
    if (r == 0) {
      c--;
    } else if (c == 0) {
      r--;
    } else if (total.value(r - 1, c) <= total.value(r, c - 1)) {
      r--;
    } else {
      c--;
    }
  }
  std::reverse(path.begin(), path.end());
  return path;
}

void run(const Json& input, Tracer& t) {
  TracedGrid cost = t.grid("cost", input["cost"]);
  minimum_path_sum(cost, t);
}

ALGOVIZ_TOPIC("dynamic-programming/minimum-path-sum", run)

}  // namespace
