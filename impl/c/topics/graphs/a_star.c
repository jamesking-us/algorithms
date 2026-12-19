// A* search on a grid: Dijkstra's algorithm steered by an estimate of the distance to go.
#include <stdlib.h>

#include "algoviz/topic.h"

// The number of steps from a to b if there were no walls: never an overestimate.
static int manhattan(const AvGrid *grid, int a, int b) {
  return abs(av_grid_row(grid, a) - av_grid_row(grid, b)) + abs(av_grid_col(grid, a) - av_grid_col(grid, b));
}

// Return the cells of a shortest path from start to goal, or an empty list if there is none.
static AvInts a_star(AvGrid *grid, AvTracer *t, int start, int goal) {
  const int unreached = av_grid_size(grid);
  int *cost = AV_NEW(int, av_grid_size(grid));
  int *parent = AV_NEW(int, av_grid_size(grid));
  bool *done = AV_NEW(bool, av_grid_size(grid));
  for (int cell = 0; cell < av_grid_size(grid); cell++) {
    cost[cell] = unreached;
    parent[cell] = -1;
  }
  AvPriorityQueue *open_set = av_priority_queue(t, "open", "grid");

  av_grid_mark_cell(grid, goal, "target");
  cost[start] = 0;
  av_grid_set_cell(grid, start, 0);
  av_grid_mark_cell(grid, start, "frontier");
  av_priority_queue_push(open_set, start, manhattan(grid, start, goal));

  while (!av_priority_queue_empty(open_set)) {
    int u = av_priority_queue_pop(open_set);
    if (done[u]) {
      continue;  // a stale entry: u was expanded earlier at a lower cost
    }
    done[u] = true;
    av_grid_mark_cell(grid, u, "active");
    if (u == goal) {
      break;
    }
    for (int k = 0; k < av_grid_neighbor_count(grid, u); k++) {
      int v = av_grid_neighbor(grid, u, k);
      int candidate = cost[u] + 1;
      if (candidate < cost[v]) {
        cost[v] = candidate;
        parent[v] = u;
        av_grid_set_cell(grid, v, candidate);
        av_grid_mark_cell(grid, v, "frontier");
        av_priority_queue_push(open_set, v, candidate + manhattan(grid, v, goal));
      }
    }
    av_grid_mark_cell(grid, u, "visited");
  }

  AvInts path = {0};
  if (done[goal]) {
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
  } else {
    av_note(t, "The open set is empty: there is no route to the goal");
  }
  return path;
}

static void run(const AvJson *input, AvTracer *t) {
  AvGrid *grid = av_grid(t, "grid", av_get(input, "grid"));
  const AvJson *start = av_get(input, "start");
  const AvJson *goal = av_get(input, "goal");
  a_star(grid, t, av_grid_cell(grid, (int)av_at_int(start, 0), (int)av_at_int(start, 1)),
         av_grid_cell(grid, (int)av_at_int(goal, 0), (int)av_at_int(goal, 1)));
}

ALGOVIZ_TOPIC("graphs/a-star", run);
