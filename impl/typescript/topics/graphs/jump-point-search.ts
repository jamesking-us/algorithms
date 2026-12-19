// Jump point search: A* on a uniform grid that skips over the cells where every best path looks the same.
import type { GridSpec, TracedGrid, Tracer } from '#algoviz';

const STRAIGHT = 10; // the cost of one step: 14 is close to 10·√2
const DIAGONAL = 14;
// the four straight steps, then the diagonals
const COMPASS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1], [-1, 1], [1, 1], [1, -1], [-1, -1]];

/** The cost from a to b if there were no walls: diagonal steps while both coordinates differ, straight ones after. */
function octile(grid: TracedGrid, a: number, b: number): number {
  const rows = Math.abs(grid.row(a) - grid.row(b));
  const cols = Math.abs(grid.col(a) - grid.col(b));
  return STRAIGHT * Math.max(rows, cols) + (DIAGONAL - STRAIGHT) * Math.min(rows, cols);
}

function isOpen(grid: TracedGrid, r: number, c: number): boolean {
  return 0 <= r && r < grid.rows() && 0 <= c && c < grid.cols() && !grid.isWall(r, c);
}

/** Whether a step from (r, c) in direction (dr, dc) is allowed. A diagonal step may not cut a corner:
 * both cells it passes between must be open. */
function canStep(grid: TracedGrid, r: number, c: number, dr: number, dc: number): boolean {
  return isOpen(grid, r + dr, c + dc) && isOpen(grid, r + dr, c) && isOpen(grid, r, c + dc);
}

/**
 * After a straight step (dr, dc) into (r, c): must the cell beside it, on the given side (1 or -1), be reached through here?
 *
 * It must if it is open and the cell behind it is a wall: then nothing could step to it
 * diagonally from the cell we came from.
 */
function forced(grid: TracedGrid, r: number, c: number, dr: number, dc: number, side: number): boolean {
  const besideR = r + side * dc;
  const besideC = c + side * dr;
  return isOpen(grid, besideR, besideC) && !isOpen(grid, besideR - dr, besideC - dc);
}

/** One search on one grid, with the cells it has shown so far. */
class JumpPointSearch {
  private readonly grid: TracedGrid;
  private readonly t: Tracer;
  private readonly goal: number;
  private readonly shown: boolean[]; // cells that already have a colour: scanned, queued or the goal
  scanned = 0; // how many cells the scans have passed over
  expanded = 0; // how many cells have been taken off the queue and expanded
  private readonly explained = [false, false]; // whether a straight and a diagonal jump point have been explained yet

  constructor(grid: TracedGrid, t: Tracer, goal: number) {
    this.grid = grid;
    this.t = t;
    this.goal = goal;
    this.shown = new Array<boolean>(grid.size()).fill(false);
    this.shown[goal] = true;
  }

  /**
   * Scan from (r, c) in direction (dr, dc) and return the first jump point, or -1 if the scan ends at a wall.
   *
   * A jump point is the goal, a cell with a forced neighbour, or a cell on a diagonal from
   * which a straight scan finds one of those.
   */
  private jump(r: number, c: number, dr: number, dc: number): number {
    while (canStep(this.grid, r, c, dr, dc)) {
      r += dr;
      c += dc;
      const cell = this.grid.cell(r, c);
      if (cell === this.goal) {
        return cell;
      }
      if (dr === 0 || dc === 0) {
        if (forced(this.grid, r, c, dr, dc, 1) || forced(this.grid, r, c, dr, dc, -1)) {
          return cell;
        }
      } else if (this.jump(r, c, dr, 0) !== -1) {
        return cell;
      } else if (this.jump(r, c, 0, dc) !== -1) {
        return cell;
      }
      this.passOver(cell);
    }
    return -1;
  }

  /** Show that a scan went through a cell without stopping: it never enters the queue from this direction. */
  private passOver(cell: number): void {
    if (!this.shown[cell]) {
      this.shown[cell] = true;
      this.scanned += 1;
      this.grid.markCell(cell, 'visited');
    }
  }

  /**
   * The directions worth scanning from a cell, given the jump point it was reached from.
   *
   * Every other direction leads to cells that are reached at least as cheaply without
   * passing through this cell.
   */
  private directions(cell: number, parent: number): [number, number][] {
    if (parent === -1) {
      return COMPASS;
    }
    const r = this.grid.row(cell);
    const c = this.grid.col(cell);
    const dr = sign(r - this.grid.row(parent));
    const dc = sign(c - this.grid.col(parent));
    if (dr !== 0 && dc !== 0) {
      return [[dr, 0], [0, dc], [dr, dc]];
    }
    const result: [number, number][] = [[dr, dc]];
    for (const side of [1, -1]) {
      if (forced(this.grid, r, c, dr, dc, side)) {
        result.push([side * dc, side * dr]);
        result.push([dr + side * dc, dc + side * dr]);
      }
    }
    return result;
  }

  /** Return the cells of a cheapest path from start to the goal, or [] if there is none. */
  search(start: number): number[] {
    const grid = this.grid;
    const goal = this.goal;
    const cost = new Array<number>(grid.size()).fill(-1);
    const parent = new Array<number>(grid.size()).fill(-1);
    const done = new Array<boolean>(grid.size()).fill(false);
    const openSet = this.t.priorityQueue('open', 'grid');

    grid.markCell(goal, 'target');
    cost[start] = 0;
    this.shown[start] = true;
    grid.setCell(start, 0);
    grid.markCell(start, 'frontier');
    openSet.push(start, octile(grid, start, goal));

    while (!openSet.empty()) {
      const u = openSet.pop();
      if (done[u]) {
        continue; // a stale entry: u was expanded earlier at a lower cost
      }
      done[u] = true;
      this.expanded += 1;
      this.t.set('expanded', this.expanded);
      grid.markCell(u, 'active');
      if (u === goal) {
        break;
      }
      for (const [dr, dc] of this.directions(u, parent[u])) {
        this.t.set('scan', compassName(dr, dc));
        const v = this.jump(grid.row(u), grid.col(u), dr, dc);
        if (v === -1 || done[v]) {
          continue;
        }
        this.explain(v, dr, dc);
        const candidate = cost[u] + octile(grid, u, v);
        if (cost[v] === -1 || candidate < cost[v]) {
          cost[v] = candidate;
          parent[v] = u;
          this.shown[v] = true;
          grid.setCell(v, candidate);
          grid.markCell(v, 'frontier');
          openSet.push(v, candidate + octile(grid, v, goal));
        }
      }
      grid.markCell(u, 'done');
    }

    if (!done[goal]) {
      this.t.note('The open set is empty: there is no route to the goal');
      return [];
    }
    this.t.set('path cost', cost[goal]);
    return this.markPath(parent);
  }

  /** Say why a scan stopped at v, the first time a straight scan stops and the first time a diagonal one does. */
  private explain(v: number, dr: number, dc: number): void {
    const kind = dr === 0 || dc === 0 ? 0 : 1;
    if (v === this.goal || this.explained[kind]) {
      return;
    }
    this.explained[kind] = true;
    const where = `(${this.grid.row(v)}, ${this.grid.col(v)})`;
    if (kind === 0) {
      this.t.note(
        `The scan stops at ${where}: a wall hides the cell beside it from the cells behind, ` +
          'so a best path to that cell may have to turn here',
      );
    } else {
      this.t.note(
        `The diagonal scan stops at ${where}: a straight scan from it reaches the goal or a cell ` +
          'where a path may turn, so a best path may leave the diagonal here',
      );
    }
  }

  /** Walk back from the goal through the jump points, filling in the cells between them. */
  private markPath(parent: number[]): number[] {
    const grid = this.grid;
    const path = [this.goal];
    let cell = this.goal;
    while (parent[cell] !== -1) {
      const previous = parent[cell];
      let r = grid.row(cell);
      let c = grid.col(cell);
      const dr = sign(grid.row(previous) - r);
      const dc = sign(grid.col(previous) - c);
      while (cell !== previous) {
        r += dr;
        c += dc;
        cell = grid.cell(r, c);
        path.push(cell);
      }
    }
    path.reverse();
    for (const step of path) {
      grid.markCell(step, 'path');
    }
    return path;
  }
}

function sign(x: number): number {
  return (x > 0 ? 1 : 0) - (x < 0 ? 1 : 0);
}

function compassName(dr: number, dc: number): string {
  const vertical = ['north', '', 'south'][dr + 1];
  const horizontal = ['west', '', 'east'][dc + 1];
  return vertical + (vertical !== '' && horizontal !== '' ? '-' : '') + horizontal;
}

/**
 * How many cells plain A* takes off its queue on the same map, with the same costs and the same estimate.
 *
 * It uses one of the tracer's queues so that ties are broken the same way in every language.
 */
function aStarExpansions(grid: TracedGrid, t: Tracer, start: number, goal: number): number {
  const cost = new Array<number>(grid.size()).fill(-1);
  const done = new Array<boolean>(grid.size()).fill(false);
  const queue = t.priorityQueue('a-star');
  cost[start] = 0;
  queue.push(start, octile(grid, start, goal));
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
    for (const [dr, dc] of COMPASS) {
      if (canStep(grid, r, c, dr, dc)) {
        const v = grid.cell(r + dr, c + dc);
        const candidate = cost[u] + (dr === 0 || dc === 0 ? STRAIGHT : DIAGONAL);
        if (cost[v] === -1 || candidate < cost[v]) {
          cost[v] = candidate;
          queue.push(v, candidate + octile(grid, v, goal));
        }
      }
    }
  }
  return expanded;
}

/**
 * Return the cells of a cheapest path from start to goal, or [] if there is none.
 *
 * Steps go to any of the eight neighbours; a diagonal step may not cut a corner.
 */
export function jumpPointSearch(grid: TracedGrid, t: Tracer, start: number, goal: number): number[] {
  const search = new JumpPointSearch(grid, t, goal);
  const path = search.search(start);
  t.pause(); // the comparison is not part of the search: run it without recording
  const plain = aStarExpansions(grid, t, start, goal);
  t.resume();
  t.note(
    `Jump point search took ${search.expanded} cells off its queue and scanned ${search.scanned}. ` +
      `A* on the same map takes ${plain} cells off its queue`,
  );
  return path;
}

export function run(input: { grid: GridSpec; start: [number, number]; goal: [number, number] }, t: Tracer): void {
  const grid = t.grid('grid', input.grid);
  jumpPointSearch(grid, t, grid.cell(...input.start), grid.cell(...input.goal));
}
