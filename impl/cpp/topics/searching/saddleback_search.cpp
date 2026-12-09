// Saddleback search: find a value in a matrix whose rows and columns are sorted, from the top-right corner.
#include <utility>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Return {row, column} of target in m, or {-1, -1} if it is absent.
// Every row of m rises from left to right and every column rises from top to bottom.
std::pair<int, int> saddleback_search(TracedGrid& m, Tracer& t, int target) {
  t.set("target", target);
  int r = 0;
  int c = m.cols() - 1;
  while (r < m.rows() && c >= 0) {
    int value = m.get(r, c);
    if (value == target) {
      m.mark(r, c, "path");
      return {r, c};
    }
    if (value > target) {
      // Everything below in this column is larger still: rule the column out.
      for (int below = r; below < m.rows(); below++) {
        m.mark(below, c, "rejected");
      }
      c--;
    } else {
      // Everything to the left in this row is smaller still: rule the row out.
      for (int left = c; left >= 0; left--) {
        m.mark(r, left, "rejected");
      }
      r++;
    }
  }
  t.note("The search walked off the matrix: the target is not in it");
  return {-1, -1};
}

void run(const Json& input, Tracer& t) {
  TracedGrid m = t.grid("matrix", input["matrix"]);
  saddleback_search(m, t, static_cast<int>(input["target"].as_int()));
}

ALGOVIZ_TOPIC("searching/saddleback-search", run)

}  // namespace
