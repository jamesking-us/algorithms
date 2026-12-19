// Greedy best-first search on a grid: always expand the cell that looks closest to the goal.
#include <stdlib.h>

#include "algoviz/topic.h"

// The number of steps from a to b if there were no walls.
static int manhattan(const AvGrid *grid, int a, int b) {
  return abs(av_grid_row(grid, a) - av_grid_row(grid, b)) + abs(av_grid_col(grid, a) - av_grid_col(grid, b));
}

// Return the cells of a path from start to goal, not always a shortest one, or an empty list if there is none.
static AvInts greedy_best_first_search(AvGrid *grid, AvTracer *t, int start, int goal) {
  int *parent = AV_NEW(int, av_grid_size(grid));
  bool *discovered = AV_NEW(bool, av_grid_size(grid));
  for (int cell = 0; cell < av_grid_size(grid); cell++) parent[cell] = -1;
  AvPriorityQueue *open_set = av_priority_queue(t, "open", "grid");

  av_grid_mark_cell(grid, goal, "target");
  discovered[start] = true;
  av_grid_set_cell(grid, start, manhattan(grid, start, goal));
  av_grid_mark_cell(grid, start, "frontier");
  av_priority_queue_push(open_set, start, manhattan(grid, start, goal));

  bool reached = false;
  while (!av_priority_queue_empty(open_set)) {
    int u = av_priority_queue_pop(open_set);
    av_grid_mark_cell(grid, u, "active");
    if (u == goal) {
      reached = true;
      break;
    }
    for (int k = 0; k < av_grid_neighbor_count(grid, u); k++) {
      int v = av_grid_neighbor(grid, u, k);
      if (!discovered[v]) {
        discovered[v] = true;
        parent[v] = u;  // the first way in is kept, however long it was
        int estimate = manhattan(grid, v, goal);
        av_grid_set_cell(grid, v, estimate);
        av_grid_mark_cell(grid, v, "frontier");
        av_priority_queue_push(open_set, v, estimate);
      }
    }
    av_grid_mark_cell(grid, u, "visited");
  }

  AvInts path = {0};
  if (reached) {
    int cell = goal;
    while (cell != -1) {
      av_push(&path, cell);
      av_grid_mark_cell(grid, cell, "path");
      cell = parent[cell];
    }
    for (int i = 0, j = path.len - 1; i < j; i++, j--) {
      int swap = path.items[i];
      path.items[i] = path.items[j];
      path.items[j] = swap;
    }
    av_set(t, "steps", av_int(path.len - 1));
  } else {
    av_note(t, "The open set is empty: there is no route to the goal");
  }
  return path;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *grid = av_grid(t, "grid", av_get(input, "grid"));
  const AvJson *start = av_get(input, "start");
  const AvJson *goal = av_get(input, "goal");
  greedy_best_first_search(grid, t, av_grid_cell(grid, (int)av_at_int(start, 0), (int)av_at_int(start, 1)),
                           av_grid_cell(grid, (int)av_at_int(goal, 0), (int)av_at_int(goal, 1)));
}

ALGOVIZ_TOPIC("graphs/greedy-best-first-search", run);
