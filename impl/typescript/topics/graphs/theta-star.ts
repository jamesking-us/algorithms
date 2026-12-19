// Theta*: A* on a grid whose paths may run at any angle, because a cell may take its parent's parent as its own when it can see it.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

// the four straight steps, then the diagonals
const STEPS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1], [-1, 1], [1, 1], [1, -1], [-1, -1]];

/**
 * The square root by Newton's iteration.
 *
 * Lengths along a line at any angle need real square roots. Newton's iteration is written out, with
 * a fixed number of steps, so that all four languages of this site compute exactly the same
 * numbers. In your own code, call the library's sqrt.
 */
function squareRoot(value: number): number {
  if (value <= 0.0) {
    return 0.0;
  }
  let root = (value + 1.0) / 2.0; // never below the true root
  for (let i = 0; i < 40; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

/** The straight-line distance between the centres of two cells. */
function distance(grid: TracedGrid, a: number, b: number): number {
  const dr = grid.row(a) - grid.row(b);
  const dc = grid.col(a) - grid.col(b);
  return squareRoot(dr * dr + dc * dc);
}

function isOpen(grid: TracedGrid, r: number, c: number): boolean {
  return r >= 0 && r < grid.rows() && c >= 0 && c < grid.cols() && !grid.isWall(r, c);
}

/** A step to one of the eight neighbours. A diagonal step may not cut a corner: both cells beside it must be open. */
function canStep(grid: TracedGrid, r: number, c: number, dr: number, dc: number): boolean {
  return isOpen(grid, r + dr, c + dc) && isOpen(grid, r + dr, c) && isOpen(grid, r, c + dc);
}

/**
 * The cells that the straight segment from the centre of a to the centre of b passes through, after a.
 *
 * Only whole numbers are used. `error` says which grid line the segment crosses next: a line
 * between columns if it is positive, a line between rows if it is negative, and a corner of four
 * cells if it is zero. At a corner the segment also touches the two cells beside it; with
 * `corners` they are included.
 */
function lineCells(grid: TracedGrid, a: number, b: number, corners: boolean): number[] {
  let r = grid.row(a);
  let c = grid.col(a);
  const rEnd = grid.row(b);
  const cEnd = grid.col(b);
  const rows = Math.abs(rEnd - r);
  const cols = Math.abs(cEnd - c);
  const stepR = rEnd > r ? 1 : -1;
  const stepC = cEnd > c ? 1 : -1;
  let error = cols - rows;
  const cells: number[] = [];
  while (r !== rEnd || c !== cEnd) {
    if (error > 0) {
      c += stepC;
      error -= 2 * rows;
    } else if (error < 0) {
      r += stepR;
      error += 2 * cols;
    } else {
      if (corners) {
        cells.push(grid.cell(r, c + stepC));
        cells.push(grid.cell(r + stepR, c));
      }
      r += stepR;
      c += stepC;
      error += 2 * cols - 2 * rows;
    }
    cells.push(grid.cell(r, c));
  }
  return cells;
}

/** Whether the segment between the centres of a and b touches no wall. */
function lineOfSight(grid: TracedGrid, a: number, b: number): boolean {
  for (const cell of lineCells(grid, a, b, true)) {
    if (grid.isWall(grid.row(cell), grid.col(cell))) {
      return false;
    }
  }
  return true;
}

/** Return the turning points of a short any-angle path from start to goal, or [] if there is none. */
export function thetaStar(grid: TracedGrid, t: Tracer, start: number, goal: number): number[] {
  const cost = new Array<number>(grid.size()).fill(0.0);
  const parent = new Array<number>(grid.size()).fill(-1);
  const done = new Array<boolean>(grid.size()).fill(false);
  const openSet = t.priorityQueue('open', 'grid');
  let explained = false;
  let expanded = 0;

  grid.markCell(goal, 'target');
  parent[start] = start;
  grid.setReal(grid.row(start), grid.col(start), 0.0);
  grid.markCell(start, 'frontier');
  openSet.push(start, distance(grid, start, goal));

  while (!openSet.empty()) {
    const u = openSet.pop();
    if (done[u]) {
      continue; // a stale entry: u was expanded earlier at a lower cost
    }
    done[u] = true;
    expanded += 1;
    t.set('expanded', expanded);
    grid.markCell(u, 'active');
    if (u === goal) {
      break;
    }
    const r = grid.row(u);
    const c = grid.col(u);
    for (const [dr, dc] of STEPS) {
      if (!canStep(grid, r, c, dr, dc)) {
        continue;
      }
      const v = grid.cell(r + dr, c + dc);
      if (done[v]) {
        continue;
      }
      const p = parent[u];
      let via: number;
      let candidate: number;
      if (lineOfSight(grid, p, v)) {
        via = p; // straight from u's parent, skipping u
        candidate = cost[p] + distance(grid, p, v);
      } else {
        via = u; // one step from u, as in A*
        candidate = cost[u] + distance(grid, u, v);
      }
      if (parent[v] === -1 || candidate < cost[v]) {
        cost[v] = candidate;
        parent[v] = via;
        grid.setReal(r + dr, c + dc, candidate);
        grid.markCell(v, 'frontier');
        openSet.push(v, candidate + distance(grid, v, goal));
        if (via !== u && !explained) {
          explained = true;
          t.note(
            `(${r + dr}, ${c + dc}) can see (${grid.row(via)}, ${grid.col(via)}), the parent of (${r}, ${c}): ` +
              'its cost is measured along the straight line from there',
          );
        }
      }
    }
    grid.markCell(u, 'visited');
  }

  if (!done[goal]) {
    t.note('The open set is empty: there is no route to the goal');
    return [];
  }
  const points = [goal];
  while (points[points.length - 1] !== start) {
    points.push(parent[points[points.length - 1]]);
  }
  points.reverse();
  for (let k = 1; k < points.length; k++) {
    for (const cell of lineCells(grid, points[k - 1], points[k], false)) {
      grid.markCell(cell, 'path');
    }
  }
  for (const point of points) {
    grid.markCell(point, 'pivot');
  }
  t.set('Theta* length', cost[goal]);
  return points;
}

/** Plain A* with the same eight steps and the same estimate: its path, its length and how many cells it expanded. */
function aStar(grid: TracedGrid, t: Tracer, start: number, goal: number): [number[], number, number] {
  const cost = new Array<number>(grid.size()).fill(0.0);
  const parent = new Array<number>(grid.size()).fill(-1);
  const done = new Array<boolean>(grid.size()).fill(false);
  const queue = t.priorityQueue('a-star queue');
  parent[start] = start;
  queue.push(start, distance(grid, start, goal));
  let expanded = 0;
  while (!queue.empty()) {
    const u = queue.pop();
    if (done[u]) {
      continue;
    }
    done[u] = true;
    expanded += 1;
    if (u === goal) {
      break;
    }
    const r = grid.row(u);
    const c = grid.col(u);
    for (const [dr, dc] of STEPS) {
      if (canStep(grid, r, c, dr, dc)) {
        const v = grid.cell(r + dr, c + dc);
        const candidate = cost[u] + distance(grid, u, v);
        if (parent[v] === -1 || candidate < cost[v]) {
          cost[v] = candidate;
          parent[v] = u;
          queue.push(v, candidate + distance(grid, v, goal));
        }
      }
    }
  }
  if (!done[goal]) {
    return [[], 0.0, expanded];
  }
  const path = [goal];
  while (path[path.length - 1] !== start) {
    path.push(parent[path[path.length - 1]]);
  }
  path.reverse();
  return [path, cost[goal], expanded];
}

/** Run A* without recording it, and draw its path on a second copy of the map. */
function compare(grid: TracedGrid, aStarGrid: TracedGrid, t: Tracer, start: number, goal: number): void {
  t.pause();
  const [path, length, expanded] = aStar(grid, t, start, goal);
  t.resume();
  aStarGrid.markCell(goal, 'target');
  for (const cell of path) {
    aStarGrid.markCell(cell, 'path');
  }
  t.set('A* length', length);
  t.note(`A* with the same eight steps can only turn at 45 or 90 degrees. It expanded ${expanded} cells`);
}

export function run(input: { grid: GridSpec; start: [number, number]; goal: [number, number] }, t: Tracer): void {
  t.legend('pivot', 'Turning point');
  const grid = t.grid('map', input.grid);
  const start = grid.cell(input.start[0], input.start[1]);
  const goal = grid.cell(input.goal[0], input.goal[1]);
  if (thetaStar(grid, t, start, goal).length > 0) {
    compare(grid, t.grid('a-star', input.grid), t, start, goal);
  }
}
