// Flood fill: paint every cell that can be reached from a start cell, by recursion.
#include "algoviz/topic.h"

// Paint this cell, then every unpainted cell that can be reached through it.
static void fill(AvGrid *grid, AvTracer *t, int cell, int depth, bool *painted, AvInts *order) {
  av_enter_with(t, "fill", {"r", av_int(av_grid_row(grid, cell))}, {"c", av_int(av_grid_col(grid, cell))});
  painted[cell] = true;
  av_push(order, cell);
  av_grid_set_cell(grid, cell, depth);  // how many calls are open, this one included
  av_grid_mark_cell(grid, cell, "active");
  for (int k = 0; k < av_grid_neighbor_count(grid, cell); k++) {
    int neighbor = av_grid_neighbor(grid, cell, k);
    if (!painted[neighbor]) {
      fill(grid, t, neighbor, depth + 1, painted, order);
    }
  }
  av_grid_mark_cell(grid, cell, "done");
  av_exit(t);
}

// Return the cells reachable from start, in the order they were painted.
static AvInts flood_fill(AvGrid *grid, AvTracer *t, int start) {
  bool *painted = AV_NEW(bool, av_grid_size(grid));
  AvInts order = {0};
  fill(grid, t, start, 1, painted, &order);
  av_set(t, "painted", av_int(order.len));
  return order;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *grid = av_grid(t, "grid", av_get(input, "grid"));
  const AvJson *s = av_get(input, "start");
  int start = av_grid_cell(grid, (int)av_at_int(s, 0), (int)av_at_int(s, 1));
  flood_fill(grid, t, start);
}

ALGOVIZ_TOPIC("recursion/flood-fill", run);
