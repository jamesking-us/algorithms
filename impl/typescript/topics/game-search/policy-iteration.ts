// Policy iteration: work out what a fixed plan is worth, improve the plan with that, and repeat until it holds.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

const ARROWS = '↑→↓←'; // the four moves, in the order a cell's neighbours are listed
const ROW_STEP = [-1, 0, 1, 0];
const COL_STEP = [0, 1, 0, -1];

/** The open cells of a map as the states of a graph, with an arrow to each open cell next door. */
class GridWorld {
  rows: number;
  cols: number;
  state: number[][] = []; // the state of each open cell
  row: number[] = [];
  col: number[] = [];

  constructor(cells: string[]) {
    this.rows = cells.length;
    this.cols = cells[0].length;
    for (let r = 0; r < this.rows; r++) {
      this.state.push(new Array<number>(this.cols).fill(-1));
    }
    for (let r = 0; r < this.rows; r++) {
      for (let c = 0; c < this.cols; c++) {
        if (cells[r][c] !== '#') {
          this.state[r][c] = this.row.length;
          this.row.push(r);
          this.col.push(c);
        }
      }
    }
  }

  /** The state one move away, or -1 if a wall or the edge is in the way. */
  nextTo(s: number, move: number): number {
    const r = this.row[s] + ROW_STEP[move];
    const c = this.col[s] + COL_STEP[move];
    if (r < 0 || r >= this.rows || c < 0 || c >= this.cols) {
      return -1;
    }
    return this.state[r][c];
  }

  /** States where the cells are; the exits have no way out. */
  drawing(goal: number, pit: number): GraphSpec {
    const nodes: GraphSpec['nodes'] = [];
    const edges: number[][] = [];
    for (let s = 0; s < this.row.length; s++) {
      const x = (this.col[s] + 0.5) / this.cols;
      const y = (this.row[s] + 0.5) / this.rows;
      nodes.push({ label: `${this.row[s]},${this.col[s]}`, x, y });
      if (s !== goal && s !== pit) {
        for (let move = 0; move < 4; move++) {
          if (this.nextTo(s, move) !== -1) {
            edges.push([s, this.nextTo(s, move)]);
          }
        }
      }
    }
    return { directed: true, nodes, edges };
  }
}

/**
 * Reaching the goal is worth +1 and falling into the pit -1, and either ends the game. Every
 * other move earns the step reward and always succeeds. The policy is an arrow out of every cell.
 */
class PolicyIteration {
  world: GridWorld;
  graph: TracedGraph;
  goal: number;
  pit: number;
  stepReward: number;
  discount: number;
  t: Tracer;
  values: number[];
  policy: number[]; // the state each state's arrow leads to; -1 at the exits

  constructor(
    world: GridWorld, graph: TracedGraph, goal: number, pit: number, stepReward: number, discount: number, t: Tracer,
  ) {
    this.world = world;
    this.graph = graph;
    this.goal = goal;
    this.pit = pit;
    this.stepReward = stepReward;
    this.discount = discount;
    this.t = t;
    this.values = new Array<number>(graph.size()).fill(0.0);
    this.values[goal] = 1.0;
    this.values[pit] = -1.0;
    this.policy = new Array<number>(graph.size()).fill(-1);
  }

  /** Whether the player has a move to choose in this state. */
  chooses(s: number): boolean {
    return s !== this.goal && s !== this.pit && this.policy[s] !== -1;
  }

  /** Every cell starts with the same move where it can make it, or the next one clockwise that it can. */
  firstPolicy(firstMove: number): void {
    for (let s = 0; s < this.graph.size(); s++) {
      if (s === this.goal || s === this.pit) {
        continue;
      }
      for (let turn = 0; turn < 4; turn++) {
        const target = this.world.nextTo(s, (firstMove + turn) % 4);
        if (target !== -1) {
          this.policy[s] = target;
          this.graph.markEdge(s, target, 'tree');
          break;
        }
      }
    }
  }

  /** One pass of the update V(s) = step reward + discount × V(where the arrow leads), in place. */
  sweep(): number {
    let largest = 0.0;
    for (let s = 0; s < this.graph.size(); s++) {
      if (!this.chooses(s)) {
        continue;
      }
      this.graph.markNode(s, 'active');
      const value = this.stepReward + this.discount * this.values[this.policy[s]];
      let change = value - this.values[s];
      if (change < 0) {
        change = -change;
      }
      largest = Math.max(largest, change);
      this.values[s] = value;
      this.graph.setValue(s, value);
      this.graph.markNode(s, 'idle');
    }
    return largest;
  }

  /**
   * Find what the current policy is worth from every cell by sweeping until the values settle.
   *
   * With `shown` the first sweep is recorded state by state; the rest only by their result.
   */
  evaluate(tolerance: number, maxSweeps: number, shown: boolean): number {
    const before = [...this.values];
    if (!shown) {
      this.t.pause();
    }
    let sweeps = 0;
    while (true) {
      const change = this.sweep();
      sweeps += 1;
      if (sweeps === 1 && shown) {
        this.t.note('Later sweeps repeat these steps until no value moves by more than the tolerance');
        this.t.pause();
      }
      if (change < tolerance || sweeps === maxSweeps) {
        break;
      }
    }
    this.t.resume();
    for (let s = 0; s < this.graph.size(); s++) {
      if (this.values[s] !== before[s]) {
        this.graph.setValue(s, this.values[s]); // what the unrecorded sweeps changed
      }
    }
    return sweeps;
  }

  /** Point every arrow at the neighbour that is worth most, if it is better than where it points now. */
  improve(): number {
    let changed = 0;
    for (let s = 0; s < this.graph.size(); s++) {
      if (!this.chooses(s)) {
        continue;
      }
      this.graph.markNode(s, 'active');
      let best = this.policy[s];
      let bestWorth = this.stepReward + this.discount * this.values[best];
      for (const target of this.graph.neighbors(s)) {
        const worth = this.stepReward + this.discount * this.values[target];
        if (worth > bestWorth) { // only a strictly better move replaces the current one
          best = target;
          bestWorth = worth;
        }
      }
      if (best !== this.policy[s]) {
        this.graph.markEdge(s, this.policy[s], 'idle');
        this.graph.markEdge(s, best, 'tree');
        this.policy[s] = best;
        changed += 1;
      }
      this.graph.markNode(s, 'idle');
    }
    return changed;
  }

  /** Alternate evaluation and improvement until no arrow changes. Returns the number of rounds. */
  solve(firstMove: number, tolerance: number, maxSweeps: number): number {
    const t = this.t;
    this.firstPolicy(firstMove);
    let rounds = 0;
    while (true) {
      rounds += 1;
      t.set('round', rounds);
      const sweeps = this.evaluate(tolerance, maxSweeps, rounds === 1);
      if (sweeps === maxSweeps) {
        t.note(`The values of this policy stopped at the limit of ${maxSweeps} sweeps, still changing`);
      } else {
        t.note(`The values of this policy settled after ${sweeps} sweeps. Now improve it`);
      }
      const changed = this.improve();
      if (changed === 0) {
        t.note(`No arrow changed: the policy is optimal after ${rounds} rounds`);
        return rounds;
      }
      if (changed === 1) {
        t.note('1 arrow changed; work out what the new policy is worth');
      } else {
        t.note(`${changed} arrows changed; work out what the new policy is worth`);
      }
    }
  }

  /** Follow the arrows from the start until the game ends or a state comes round again. */
  follow(start: number): number[] {
    const path = [start];
    const seen = new Array<boolean>(this.graph.size()).fill(false);
    let s = start;
    this.graph.markNode(s, 'path');
    while (this.chooses(s) && !seen[s]) {
      seen[s] = true;
      this.graph.markEdge(s, this.policy[s], 'path');
      s = this.policy[s];
      this.graph.markNode(s, 'path');
      path.push(s);
    }
    if (s === this.goal) {
      this.t.note(`From the start the policy reaches the goal in ${path.length - 1} steps`);
    } else if (s === this.pit) {
      this.t.note(`From the start the policy walks into the pit after ${path.length - 1} steps: every other way costs more`);
    } else {
      this.t.note('From the start the policy goes round in a circle: nothing makes an exit worth reaching');
    }
    return path;
  }
}

interface Input {
  world: { cells: string[] };
  start: [number, number];
  goal: [number, number];
  pit: [number, number];
  step_reward: number;
  discount: number;
  first_move: string;
  tolerance: number;
  max_sweeps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('tree', 'Policy');
  const world = new GridWorld(input.world.cells);
  const start = world.state[input.start[0]][input.start[1]];
  const goal = world.state[input.goal[0]][input.goal[1]];
  const pit = world.state[input.pit[0]][input.pit[1]];
  const graph = t.graph('world', world.drawing(goal, pit));
  graph.setValue(goal, 1.0);
  graph.markNode(goal, 'target');
  graph.setValue(pit, -1.0);
  graph.markNode(pit, 'rejected');
  const solver = new PolicyIteration(world, graph, goal, pit, input.step_reward, input.discount, t);
  solver.solve(ARROWS.indexOf(input.first_move), input.tolerance, input.max_sweeps);
  solver.follow(start);
}
