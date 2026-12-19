// Imitation learning: copy an expert instead of learning from reward. Behaviour cloning records what the
// expert does in the states the expert visits and plays that back; a state the expert never showed gets a
// default move. DAgger (dataset aggregation) then runs the learner itself, asks the expert what it would
// have done in every state the learner reached, adds those answers to the table and repeats.
import { Prng, type GridSpec, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const ARROWS = ['↑', '→', '↓', '←']; // the four moves, in the order they are tried
const ROW_STEP = [-1, 0, 1, 0];
const COL_STEP = [0, 1, 0, -1];
const DOWN = 2;

/** A grid with a start and a goal. A move into a wall or off the grid leaves the agent where it is.
 * The floor slopes: when the learner acts, with a fixed probability it slides one cell down instead
 * of making its move. The expert's own demonstrations never slip. */
class World {
  readonly grid: TracedGrid;
  readonly start: number;
  readonly goal: number;
  readonly slip: number;
  readonly prng: Prng;
  readonly distance: number[];

  constructor(grid: TracedGrid, start: number, goal: number, slip: number, prng: Prng) {
    this.grid = grid;
    this.start = start;
    this.goal = goal;
    this.slip = slip;
    this.prng = prng;
    // The expert knows the map: it heads for the goal by the shortest way from wherever it is.
    this.distance = new Array<number>(grid.size()).fill(-1);
    this.distance[goal] = 0;
    const queue = [goal];
    let head = 0;
    while (head < queue.length) {
      // breadth-first search outwards from the goal
      const cell = queue[head];
      head += 1;
      for (let move = 0; move < 4; move++) {
        const beside = this.after(cell, move);
        if (this.distance[beside] === -1) {
          this.distance[beside] = this.distance[cell] + 1;
          queue.push(beside);
        }
      }
    }
  }

  /** The cell a move leads to: the same cell when a wall or the edge is in the way. */
  after(cell: number, move: number): number {
    const r = this.grid.row(cell) + ROW_STEP[move];
    const c = this.grid.col(cell) + COL_STEP[move];
    if (r < 0 || r >= this.grid.rows() || c < 0 || c >= this.grid.cols() || this.grid.isWall(r, c)) {
      return cell;
    }
    return this.grid.cell(r, c);
  }

  /** What the expert would do here: the first move that brings the goal one step closer. */
  expertMove(cell: number): number {
    for (let move = 0; move < 4; move++) {
      if (this.distance[this.after(cell, move)] < this.distance[cell]) {
        return move;
      }
    }
    return 0; // only at the goal, or where the goal cannot be reached
  }

  /** The move actually made when the learner intends `move`: now and then it slides down instead. */
  slipped(move: number): number {
    const u = this.prng.nextDouble();
    return u >= this.slip ? move : DOWN;
  }
}

/** A table from cells to moves, filled in only where the expert has been asked. Everywhere else the
 * learner plays the default: the move that is the answer in the largest number of labelled cells. */
class Learner {
  readonly world: World;
  readonly view: TracedGrid;
  readonly t: Tracer;
  readonly label: number[]; // the expert's move for each cell it has labelled
  default = 0;
  queries = 0; // how many times the expert has been asked
  readonly shown: number[];

  constructor(world: World, view: TracedGrid, t: Tracer) {
    this.world = world;
    this.view = view;
    this.t = t;
    this.label = new Array<number>(world.grid.size()).fill(-1);
    this.shown = new Array<number>(world.grid.size()).fill(-1);
  }

  move(cell: number): number {
    return this.label[cell] !== -1 ? this.label[cell] : this.default;
  }

  /** Add the expert's answer for one cell to the table. */
  askExpert(cell: number): void {
    this.queries += 1;
    if (this.label[cell] === -1) {
      this.label[cell] = this.world.expertMove(cell);
      this.view.markCell(cell, 'done');
    }
  }

  /** Retrain: work out the default move again and bring the picture up to date. */
  fit(): void {
    const counts = [0, 0, 0, 0];
    for (let cell = 0; cell < this.label.length; cell++) {
      if (this.label[cell] !== -1) {
        counts[this.label[cell]] += 1;
      }
    }
    this.default = 0;
    for (let move = 1; move < 4; move++) {
      if (counts[move] > counts[this.default]) {
        this.default = move;
      }
    }
    const grid = this.world.grid;
    for (let cell = 0; cell < this.label.length; cell++) {
      if (grid.isWall(grid.row(cell), grid.col(cell)) || cell === this.world.goal) {
        continue;
      }
      if (this.move(cell) !== this.shown[cell]) {
        this.shown[cell] = this.move(cell);
        this.view.setText(grid.row(cell), grid.col(cell), ARROWS[this.shown[cell]]);
      }
    }
  }

  /** Behaviour cloning's data: the expert walks from the start to the goal and every cell it
   * passes through is labelled with the move it made there. */
  demonstrate(maxSteps: number): void {
    let cell = this.world.start;
    let steps = 0;
    while (cell !== this.world.goal && steps < maxSteps) {
      this.askExpert(cell);
      cell = this.world.after(cell, this.world.expertMove(cell));
      steps += 1;
    }
  }

  /** One episode of the learner acting on its own table, with slips. Returns the cells it stood
   * in and whether it reached the goal. */
  walk(maxSteps: number, shown: boolean): [number[], boolean] {
    const world = this.world;
    let cell = world.start;
    const visited: number[] = [];
    if (shown) {
      this.view.markCell(cell, 'active');
    }
    while (cell !== world.goal && visited.length < maxSteps) {
      visited.push(cell);
      const arrived = world.after(cell, world.slipped(this.move(cell)));
      if (shown && arrived !== cell) {
        this.view.markCell(cell, this.label[cell] !== -1 ? 'done' : 'idle');
        this.view.markCell(arrived, 'active');
      }
      cell = arrived;
    }
    if (shown) {
      this.view.markCell(cell, cell === world.goal ? 'target' : this.label[cell] !== -1 ? 'done' : 'idle');
    }
    return [visited, cell === world.goal];
  }

  /** The share of `trials` episodes that reach the goal, in percent. The first can be shown move by move. */
  successRate(trials: number, maxSteps: number, shown: boolean): number {
    let reached = 0;
    for (let trial = 0; trial < trials; trial++) {
      const [, success] = this.walk(maxSteps, shown && trial === 0);
      if (trial === 0 && shown) {
        const where = success ? 'reaches the goal' : 'never reaches the goal';
        this.t.note(`The learner's first test walk ${where}`);
      }
      reached += success ? 1 : 0;
    }
    return Math.floor((100 * reached) / trials);
  }
}

/** Clone the expert, then improve the table for `rounds` rounds: by DAgger (the learner walks, the
 * expert labels where it went) or by cloning alone (the expert simply demonstrates again).
 * Returns the success rate after cloning and after every round. */
function train(
  learner: Learner,
  method: string,
  demos: number,
  rounds: number,
  rollouts: number,
  trials: number,
  maxSteps: number,
  chart: TracedPlot,
  t: Tracer,
): number[] {
  for (let i = 0; i < demos; i++) {
    learner.demonstrate(maxSteps);
  }
  learner.fit();
  const rates: number[] = [];
  for (let roundNumber = 0; roundNumber <= rounds; roundNumber++) {
    if (roundNumber > 0) {
      for (let i = 0; i < rollouts; i++) {
        if (method === 'dagger') {
          const [visited] = learner.walk(maxSteps, false);
          for (const cell of visited) {
            learner.askExpert(cell);
          }
        } else {
          learner.demonstrate(maxSteps);
        }
      }
      learner.fit();
    }
    t.set('round', roundNumber);
    t.set('expert queries', learner.queries);
    const labelled = learner.label.filter((move) => move !== -1).length;
    t.set('labelled cells', labelled);
    const rate = learner.successRate(trials, maxSteps, roundNumber === 0 || roundNumber === rounds);
    rates.push(rate);
    chart.add('success', roundNumber, rate);
    t.set('success %', rate);
  }
  return rates;
}

interface Input {
  world: GridSpec;
  start: [number, number];
  goal: [number, number];
  slip: number;
  seed: number;
  method: string;
  demos: number;
  rounds: number;
  rollouts: number;
  trials: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Labelled by the expert');
  t.legend('active', 'Learner');
  t.legend('target', 'Goal');
  const grid = t.grid('expert', input.world);
  const view = t.grid('learner', input.world);
  const start = grid.cell(input.start[0], input.start[1]);
  const goal = grid.cell(input.goal[0], input.goal[1]);
  const world = new World(grid, start, goal, input.slip, new Prng(input.seed));
  grid.markCell(goal, 'target');
  view.markCell(goal, 'target');
  for (let cell = 0; cell < grid.size(); cell++) {
    if (cell !== goal && !grid.isWall(grid.row(cell), grid.col(cell))) {
      grid.setText(grid.row(cell), grid.col(cell), ARROWS[world.expertMove(cell)]);
    }
  }
  const chart = t.plot('success rate', ['success'], 'round', 'walks that reach the goal, %');
  const learner = new Learner(world, view, t);
  const method = input.method;
  const rates = train(learner, method, input.demos, input.rounds, input.rollouts, input.trials, input.max_steps, chart, t);
  const last = rates[rates.length - 1];
  if (last === 100) {
    t.note(`After ${input.rounds} rounds every test walk reaches the goal`);
  } else if (method === 'dagger') {
    t.note(`After ${input.rounds} rounds ${last}% of the test walks reach the goal`);
  } else {
    t.note(`More demonstrations of the same path add nothing: still ${last}% after ${input.rounds} rounds`);
  }
}
