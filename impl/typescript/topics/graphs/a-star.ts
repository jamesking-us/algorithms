// A* search on a grid: Dijkstra's algorithm steered by an estimate of the distance to go.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** The number of steps from a to b if there were no walls: never an overestimate. */
function manhattan(grid: TracedGrid, a: number, b: number): number {
  return Math.abs(grid.row(a) - grid.row(b)) + Math.abs(grid.col(a) - grid.col(b));
}

/** Return the cells of a shortest path from start to goal, or [] if there is none. */
export function aStar(grid: TracedGrid, t: Tracer, start: number, goal: number): number[] {
  const unreached = grid.size();
  const cost = new Array<number>(grid.size()).fill(unreached);
  const parent = new Array<number>(grid.size()).fill(-1);
  const done = new Array<boolean>(grid.size()).fill(false);
  const openSet = t.priorityQueue('open', 'grid');

  grid.markCell(goal, 'target');
  cost[start] = 0;
  grid.setCell(start, 0);
  grid.markCell(start, 'frontier');
  openSet.push(start, manhattan(grid, start, goal));

  while (!openSet.empty()) {
    const u = openSet.pop();
    if (done[u]) {
      continue; // a stale entry: u was expanded earlier at a lower cost
    }
    done[u] = true;
    grid.markCell(u, 'active');
    if (u === goal) {
      break;
    }
    for (const v of grid.neighbors(u)) {
      const candidate = cost[u] + 1;
      if (candidate < cost[v]) {
        cost[v] = candidate;
        parent[v] = u;
        grid.setCell(v, candidate);
        grid.markCell(v, 'frontier');
        openSet.push(v, candidate + manhattan(grid, v, goal));
      }
    }
    grid.markCell(u, 'visited');
  }

  const path: number[] = [];
  if (done[goal]) {
    let cell = goal;
    while (cell !== -1) {
      path.push(cell);
      grid.markCell(cell, 'path');
      cell = parent[cell];
    }
    path.reverse();
  } else {
    t.note('The open set is empty: there is no route to the goal');
  }
  return path;
}

export function run(input: { grid: GridSpec; start: [number, number]; goal: [number, number] }, t: Tracer): void {
  const grid = t.grid('grid', input.grid);
  aStar(grid, t, grid.cell(...input.start), grid.cell(...input.goal));
}
