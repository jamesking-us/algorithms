// Bead sort (gravity sort): each value is a row of beads on vertical rods; let the beads fall and read the rows.
#include <algorithm>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

const char* const BEAD = "●";

// Sort a, whose values are non-negative and at most the number of rods (beads.cols()).
void bead_sort(TracedArray& a, TracedGrid& beads, Tracer& t) {
  int n = a.size();
  int rods = beads.cols();
  // Thread the beads: row i holds a[i] beads, pushed against the left.
  t.note("Thread a[i] beads onto row i, one on each of the first a[i] rods");
  std::vector<std::vector<bool>> held(n, std::vector<bool>(rods, false));  // held[r][c]: a bead at row r on rod c?
  for (int i = 0; i < n; ++i) {
    int value = a.get(i);
    for (int c = 0; c < value; ++c) {
      beads.set_text(i, c, BEAD);
      held[i][c] = true;
    }
  }
  // Let the beads fall: on every rod they slide down and pile up at the bottom.
  t.note("Let the beads fall: on each rod they slide down and pile up from the bottom row");
  for (int c = 0; c < rods; ++c) {
    t.set("rod", c + 1);
    int count = 0;
    for (int r = 0; r < n; ++r) {
      if (held[r][c]) {
        ++count;
      }
    }
    t.set("beads on the rod", count);
    for (int r = 0; r < n; ++r) {
      bool below = r >= n - count;  // after the fall the bottom `count` rows of the rod hold a bead
      if (held[r][c] && !below) {
        beads.clear(r, c);
      } else if (below && !held[r][c]) {
        beads.set_text(r, c, BEAD);
      }
      held[r][c] = below;
    }
  }
  t.set("rod", nullptr);
  t.set("beads on the rod", nullptr);
  // Read the rows from the top: each row now holds the next smallest value.
  t.note("Read the rows from the top: count the beads in each");
  for (int r = 0; r < n; ++r) {
    int count = 0;
    while (count < rods && held[r][count]) {
      ++count;
    }
    a.set(r, count);
    a.mark(r, "done");
  }
}

void run(const Json& input, Tracer& t) {
  std::vector<int> values = input["values"].as_int_vector();
  int rods = values.empty() ? 0 : *std::max_element(values.begin(), values.end());
  TracedArray a = t.array("a", values);
  std::vector<std::string> rows;
  for (int i = 0; i < static_cast<int>(values.size()); ++i) {
    rows.push_back(std::to_string(i));
  }
  std::vector<std::string> cols;
  for (int c = 0; c < rods; ++c) {
    cols.push_back(std::to_string(c + 1));
  }
  TracedGrid beads = t.table("beads", rows, cols);
  bead_sort(a, beads, t);
}

ALGOVIZ_TOPIC("sorting/bead-sort", run)

}  // namespace
