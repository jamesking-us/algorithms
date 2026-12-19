// D* Lite: plan backwards from the goal, then, when a wall appears, repair only the costs that it changed.
import type { GridSpec, TracedGrid, TracedPriorityQueue, Tracer } from '#algoviz';

const INFINITY = 1_000_000; // the cost of a cell with no route to the goal; shown as an empty cell
const SCALE = 100; // a key [k1, k2] goes into the queue as the one number k1 * SCALE + k2 (every k2 here is below 100)

/** a + b, where anything plus infinity is infinity. */
function plus(a: number, b: number): number {
  return a >= INFINITY || b >= INFINITY ? INFINITY : a + b;
}

/**
 * The planner. g is a cell's cost to the goal as last worked out; rhs is what its neighbours say it should be.
 *
 * A cell whose two numbers differ is inconsistent and waits in the queue. Search runs from the
 * goal towards the robot, so a cost is the length of the best route from the cell to the goal.
 */
class DStarLite {
  readonly grid: TracedGrid; // shows g; the search and the robot are drawn here
  readonly rhsGrid: TracedGrid; // shows rhs
  readonly t: Tracer;
  start: number; // where the robot is
  readonly goal: number;
  readonly blocked: boolean[]; // walls that appeared after the map was drawn
  readonly g: number[];
  readonly rhs: number[];
  readonly queued: boolean[];
  readonly queuedKey: number[];
  readonly open: TracedPriorityQueue<number>;
  km = 0; // how far the robot has moved since the first search: keeps old keys comparable
  expanded = 0;
  expandedState = 'visited'; // the colour of a cell expanded by this search
  readonly shown: string[]; // each cell's search colour, under the robot's plan
  readonly walked: boolean[];

  constructor(grid: TracedGrid, rhsGrid: TracedGrid, t: Tracer, start: number, goal: number, blocked: boolean[]) {
    this.grid = grid;
    this.rhsGrid = rhsGrid;
    this.t = t;
    this.start = start;
    this.goal = goal;
    this.blocked = blocked;
    this.g = new Array<number>(grid.size()).fill(INFINITY);
    this.rhs = new Array<number>(grid.size()).fill(INFINITY);
    this.queued = new Array<boolean>(grid.size()).fill(false);
    this.queuedKey = new Array<number>(grid.size()).fill(0);
    this.open = t.priorityQueue('open', 'g');
    this.shown = new Array<string>(grid.size()).fill('idle');
    this.walked = new Array<boolean>(grid.size()).fill(false);
    this.setRhs(goal, 0);
    this.updateVertex(goal);
  }

  // -- costs ----------------------------------------------------------------------------------

  /** The Manhattan distance: never more than the true number of steps. */
  h(a: number, b: number): number {
    const grid = this.grid;
    return Math.abs(grid.row(a) - grid.row(b)) + Math.abs(grid.col(a) - grid.col(b));
  }

  /** The cost of a step between neighbouring cells: 1, or infinity into or out of a new wall. */
  cost(a: number, b: number): number {
    return this.blocked[a] || this.blocked[b] ? INFINITY : 1;
  }

  /** The queue key [min(g, rhs) + h(robot, s) + km, min(g, rhs)], packed into one number. */
  key(s: number): number {
    const m = Math.min(this.g[s], this.rhs[s]);
    return (m + this.h(this.start, s) + this.km) * SCALE + m;
  }

  /** rhs as its definition says: the cheapest step to a neighbour plus that neighbour's g. */
  bestRhs(s: number): number {
    const n = this.nextStep(s);
    return n === -1 ? INFINITY : plus(this.cost(s, n), this.g[n]);
  }

  // -- what is shown ----------------------------------------------------------------------------

  setG(s: number, value: number): void {
    this.g[s] = value;
    if (value === INFINITY) {
      this.grid.clear(this.grid.row(s), this.grid.col(s));
    } else {
      this.grid.setCell(s, value);
    }
  }

  setRhs(s: number, value: number): void {
    this.rhs[s] = value;
    if (value === INFINITY) {
      this.rhsGrid.clear(this.rhsGrid.row(s), this.rhsGrid.col(s));
    } else {
      this.rhsGrid.setCell(s, value);
    }
  }

  /** Colour a cell by what the search did to it, unless the robot, the goal or a new wall is there. */
  paint(s: number, state: string): void {
    this.shown[s] = state;
    if (s !== this.start && s !== this.goal && !this.walked[s] && !this.blocked[s]) {
      this.grid.markCell(s, state);
    }
  }

  // -- the algorithm -----------------------------------------------------------------------------

  /** Put u in the queue if it is inconsistent, with its current key; forget it if it is not. */
  updateVertex(u: number): void {
    if (this.g[u] !== this.rhs[u]) {
      const k = this.key(u);
      if (!this.queued[u] || this.queuedKey[u] !== k) {
        this.queued[u] = true;
        this.queuedKey[u] = k;
        this.open.push(u, k);
        this.paint(u, 'frontier');
      }
    } else if (this.queued[u]) {
      this.queued[u] = false; // its entry stays in the queue, out of date, and is dropped when it comes up
    }
  }

  /** Expand inconsistent cells in key order until the robot's cell is consistent and no key is smaller. */
  computeShortestPath(): void {
    this.expanded = 0;
    while (
      !this.open.empty() &&
      (this.open.minPriority() < this.key(this.start) || this.rhs[this.start] > this.g[this.start])
    ) {
      const kOld = this.open.minPriority();
      const u = this.open.pop();
      if (!this.queued[u] || this.queuedKey[u] !== kOld) {
        continue; // an out-of-date entry
      }
      const kNew = this.key(u);
      if (kOld < kNew) {
        this.queuedKey[u] = kNew; // the robot has moved since u was queued: queue it again, later
        this.open.push(u, kNew);
      } else if (this.g[u] > this.rhs[u]) {
        // Overconsistent: a cheaper route was found. Settle it and tell the neighbours.
        this.queued[u] = false;
        this.setG(u, this.rhs[u]);
        this.expanded += 1;
        this.paint(u, this.expandedState);
        for (const s of this.grid.neighbors(u)) {
          const candidate = plus(this.cost(s, u), this.g[u]);
          if (s !== this.goal && candidate < this.rhs[s]) {
            this.setRhs(s, candidate);
          }
          this.updateVertex(s);
        }
      } else {
        // Underconsistent: the route u relied on got dearer. Forget g, and recheck whoever relied on u.
        const gOld = this.g[u];
        this.setG(u, INFINITY);
        this.expanded += 1;
        this.paint(u, this.expandedState);
        for (const s of this.grid.neighbors(u)) {
          if (s !== this.goal && this.rhs[s] === plus(this.cost(s, u), gOld)) {
            this.setRhs(s, this.bestRhs(s));
          }
          this.updateVertex(s);
        }
        this.updateVertex(u);
      }
    }
    this.t.set('expanded', this.expanded);
  }

  /** A wall appears at b: every step into or out of b now costs infinity. Fix the rhs of the cells this touches. */
  addWall(b: number): void {
    const gB = this.g[b];
    this.blocked[b] = true;
    this.grid.markCell(b, 'rejected');
    this.rhsGrid.markCell(b, 'rejected');
    for (const s of this.grid.neighbors(b)) {
      const before = this.blocked[s] ? INFINITY : 1; // what the step from s into b cost until now
      if (s !== this.goal && this.rhs[s] === plus(before, gB)) {
        this.setRhs(s, this.bestRhs(s)); // s's best step was into b
      }
      this.updateVertex(s);
    }
    if (this.rhs[b] !== INFINITY) {
      this.setRhs(b, INFINITY); // no step out of b is possible any more
    }
    this.updateVertex(b);
  }

  /** The neighbour with the cheapest step plus cost to the goal, or -1 if every one is infinite. Untraced. */
  nextStep(s: number): number {
    const grid = this.grid;
    const r = grid.row(s);
    const c = grid.col(s);
    let best = -1;
    let bestCost = INFINITY;
    const around: [number, number][] = [[r - 1, c], [r, c + 1], [r + 1, c], [r, c - 1]];
    for (const [nr, nc] of around) {
      if (nr >= 0 && nr < grid.rows() && nc >= 0 && nc < grid.cols() && !grid.isWall(nr, nc)) {
        const n = grid.cell(nr, nc);
        const through = plus(this.cost(s, n), this.g[n]);
        if (through < bestCost) {
          best = n;
          bestCost = through;
        }
      }
    }
    return best;
  }

  /** The cells from the robot to the goal, always taking the next step. */
  plan(): number[] {
    const cells = [this.start];
    while (cells[cells.length - 1] !== this.goal) {
      cells.push(this.nextStep(cells[cells.length - 1]));
    }
    return cells;
  }

  /** Draw the robot's plan, or with state null put back the search colours under it. */
  showPlan(cells: number[], state: string | null): void {
    for (const s of cells) {
      if (s !== this.start && s !== this.goal && !this.walked[s]) {
        this.grid.markCell(s, state !== null ? state : this.shown[s]);
      }
    }
  }
}

/** How many cells a new search on the changed map would expand. Run without recording. */
function fromScratch(grid: TracedGrid, rhsGrid: TracedGrid, t: Tracer, start: number, goal: number, blocked: boolean[]): number {
  t.pause();
  const planner = new DStarLite(grid, rhsGrid, t, start, goal, [...blocked]);
  planner.computeShortestPath();
  t.resume();
  return planner.expanded;
}

/**
 * Move a robot from start to goal, replanning when new walls appear. Returns the cells it walked through.
 *
 * `changes` lists, for a number of moves, the cells that become walls once the robot has made that many.
 */
export function dStarLite(
  grid: TracedGrid,
  rhsGrid: TracedGrid,
  t: Tracer,
  start: number,
  goal: number,
  changes: [number, number[]][],
): number[] {
  const planner = new DStarLite(grid, rhsGrid, t, start, goal, new Array<boolean>(grid.size()).fill(false));
  grid.markCell(goal, 'target');
  rhsGrid.markCell(goal, 'target');
  grid.markCell(start, 'pivot');
  planner.computeShortestPath();
  let planned = planner.rhs[start] !== INFINITY ? planner.plan() : [];
  planner.showPlan(planned, 'path');
  const walked = [start];
  let last = start;
  let moves = 0;
  while (planner.start !== goal) {
    if (planner.rhs[planner.start] === INFINITY) {
      t.note("rhs of the robot's cell is infinite: no route to the goal is left");
      break;
    }
    const step = planner.nextStep(planner.start);
    planner.walked[planner.start] = true;
    grid.markCell(planner.start, 'done');
    planner.start = step;
    grid.markCell(step, 'pivot');
    walked.push(step);
    moves += 1;
    t.set('moves', moves);
    const newWalls = changes.filter(([after]) => after === moves).flatMap(([, cells]) => cells);
    if (newWalls.length === 0 || step === goal) {
      continue;
    }
    t.note('The robot sees new walls: every step into one now costs infinity. Repair the plan instead of starting again');
    planner.showPlan(planned, null);
    planner.km += planner.h(last, planner.start);
    last = planner.start;
    t.set('km', planner.km);
    for (const b of newWalls) {
      if (b !== planner.start && b !== goal && !planner.blocked[b] && !grid.isWall(grid.row(b), grid.col(b))) {
        planner.addWall(b);
      }
    }
    planner.expandedState = 'tree';
    planner.computeShortestPath();
    const fresh = fromScratch(grid, rhsGrid, t, planner.start, goal, planner.blocked);
    t.note(`Cells expanded to repair the plan: ${planner.expanded}. A new search from scratch would expand ${fresh}`);
    planned = planner.rhs[planner.start] !== INFINITY ? planner.plan() : [];
    planner.showPlan(planned, 'path');
  }
  return walked;
}

interface Input {
  grid: GridSpec;
  start: [number, number];
  goal: [number, number];
  changes: { after: number; walls: [number, number][] }[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Robot');
  t.legend('done', 'Walked');
  t.legend('rejected', 'New wall');
  t.legend('visited', 'Expanded');
  t.legend('tree', 'Repaired');
  const grid = t.grid('g', input.grid);
  const rhsGrid = t.grid('rhs', input.grid);
  const changes: [number, number[]][] = input.changes.map((change) => [
    change.after,
    change.walls.map(([r, c]) => grid.cell(r, c)),
  ]);
  dStarLite(grid, rhsGrid, t, grid.cell(input.start[0], input.start[1]), grid.cell(input.goal[0], input.goal[1]), changes);
}
