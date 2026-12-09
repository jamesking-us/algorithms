// Flood fill: paint every cell that can be reached from a start cell, by recursion.
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

// Paint this cell, then every unpainted cell that can be reached through it.
void fill(TracedGrid& grid, Tracer& t, int cell, int depth, std::vector<bool>& painted, std::vector<int>& order) {
  t.enter("fill", {{"r", grid.row(cell)}, {"c", grid.col(cell)}});
  painted[cell] = true;
  order.push_back(cell);
  grid.set_cell(cell, depth);  // how many calls are open, this one included
  grid.mark_cell(cell, "active");
  for (int neighbor : grid.neighbors(cell)) {
    if (!painted[neighbor]) {
      fill(grid, t, neighbor, depth + 1, painted, order);
    }
  }
  grid.mark_cell(cell, "done");
  t.exit();
}

// Return the cells reachable from start, in the order they were painted.
std::vector<int> flood_fill(TracedGrid& grid, Tracer& t, int start) {
  std::vector<bool> painted(grid.size(), false);
  std::vector<int> order;
  fill(grid, t, start, 1, painted, order);
  t.set("painted", order.size());
  return order;
}

void run(const Json& input, Tracer& t) {
  TracedGrid grid = t.grid("grid", input["grid"]);
  int start = grid.cell(static_cast<int>(input["start"][0].as_int()), static_cast<int>(input["start"][1].as_int()));
  flood_fill(grid, t, start);
}

ALGOVIZ_TOPIC("recursion/flood-fill", run)

}  // namespace
