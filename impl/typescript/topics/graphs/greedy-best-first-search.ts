// Greedy best-first search on a grid: always expand the cell that looks closest to the goal.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

/** The number of steps from a to b if there were no walls. */
function manhattan(grid: TracedGrid, a: number, b: number): number {
  return Math.abs(grid.row(a) - grid.row(b)) + Math.abs(grid.col(a) - grid.col(b));
}

/** Return the cells of a path from start to goal, not always a shortest one, or [] if there is none. */
export function greedyBestFirstSearch(grid: TracedGrid, t: Tracer, start: number, goal: number): number[] {
  const parent = new Array<number>(grid.size()).fill(-1);
  const discovered = new Array<boolean>(grid.size()).fill(false);
  const openSet = t.priorityQueue('open', 'grid');

  grid.markCell(goal, 'target');
  discovered[start] = true;
  grid.setCell(start, manhattan(grid, start, goal));
  grid.markCell(start, 'frontier');
  openSet.push(start, manhattan(grid, start, goal));

  let reached = false;
  while (!openSet.empty()) {
    const u = openSet.pop();
    grid.markCell(u, 'active');
    if (u === goal) {
      reached = true;
      break;
    }
    for (const v of grid.neighbors(u)) {
      if (!discovered[v]) {
        discovered[v] = true;
        parent[v] = u; // the first way in is kept, however long it was
        const estimate = manhattan(grid, v, goal);
        grid.setCell(v, estimate);
        grid.markCell(v, 'frontier');
        openSet.push(v, estimate);
      }
    }
    grid.markCell(u, 'visited');
  }

  const path: number[] = [];
  if (reached) {
    let cell = goal;
    while (cell !== -1) {
      path.push(cell);
      grid.markCell(cell, 'path');
      cell = parent[cell];
    }
    path.reverse();
    t.set('steps', path.length - 1);
  } else {
    t.note('The open set is empty: there is no route to the goal');
  }
  return path;
}

export function run(input: { grid: GridSpec; start: [number, number]; goal: [number, number] }, t: Tracer): void {
  const grid = t.grid('grid', input.grid);
  greedyBestFirstSearch(grid, t, grid.cell(...input.start), grid.cell(...input.goal));
}
