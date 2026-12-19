// SARSA: learn how good every move is by following your own exploring policy, on a grid with a cliff.
import { Prng, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

const ARROWS = ['↑', '→', '↓', '←']; // the four moves, in the order of the table's columns
const ROW_STEP = [-1, 0, 1, 0];
const COL_STEP = [0, 1, 0, -1];
const STEP_REWARD = -1.0; // every move costs one
const CLIFF_REWARD = -100.0; // and stepping off the cliff a hundred, and back to the start

/** The move with the highest estimate, the first of them if several are equal. */
function bestOf(estimates: number[]): number {
  let best = 0;
  for (let move = 1; move < 4; move++) {
    if (estimates[move] > estimates[best]) {
      best = move;
    }
  }
  return best;
}

/**
 * An agent on a grid world with a cliff, and its estimate of every move in every cell.
 *
 * Every move costs 1. A move off the grid leaves the agent where it is; a move onto the cliff
 * costs 100 and puts it back at the start. An episode ends at the goal.
 */
class Sarsa {
  readonly world: TracedGrid;
  readonly start: number;
  readonly goal: number;
  readonly cliff: boolean[];
  readonly discount: number;
  readonly learningRate: number;
  readonly epsilon: number;
  readonly prng: Prng;
  readonly t: Tracer;
  readonly q: number[][] = [];
  readonly rowOf: number[];
  readonly table: TracedGrid;

  constructor(
    world: TracedGrid,
    start: number,
    goal: number,
    cliff: boolean[],
    discount: number,
    learningRate: number,
    epsilon: number,
    prng: Prng,
    t: Tracer,
  ) {
    this.world = world;
    this.start = start;
    this.goal = goal;
    this.cliff = cliff;
    this.discount = discount;
    this.learningRate = learningRate;
    this.epsilon = epsilon;
    this.prng = prng;
    this.t = t;
    for (let cell = 0; cell < world.size(); cell++) {
      this.q.push([0.0, 0.0, 0.0, 0.0]);
    }
    // The table has a row for every cell in which the agent has a choice to make.
    this.rowOf = new Array<number>(world.size()).fill(-1);
    const labels: string[] = [];
    for (let cell = 0; cell < world.size(); cell++) {
      if (cell !== goal && !cliff[cell]) {
        this.rowOf[cell] = labels.length;
        labels.push(`${world.row(cell)},${world.col(cell)}`);
      }
    }
    this.table = t.table('q', labels, ARROWS);
    for (let cell = 0; cell < world.size(); cell++) {
      if (cliff[cell]) {
        world.setCell(cell, -100);
        world.markCell(cell, 'rejected');
      }
    }
    world.markCell(goal, 'target');
  }

  /** The cell a move leads to: the same cell when the edge is in the way. */
  after(cell: number, move: number): number {
    const r = this.world.row(cell) + ROW_STEP[move];
    const c = this.world.col(cell) + COL_STEP[move];
    if (r < 0 || r >= this.world.rows() || c < 0 || c >= this.world.cols()) {
      return cell;
    }
    return this.world.cell(r, c);
  }

  /** Epsilon-greedy: mostly the best move known so far, but now and then a random one. */
  choose(cell: number): number {
    if (this.prng.nextDouble() < this.epsilon) {
      this.t.note('A random move this time, to explore');
      return this.prng.nextInt(4);
    }
    return bestOf(this.q[cell]);
  }

  /**
   * Walk from the start to the goal or the step limit, learning from every move. Returns the rewards collected.
   *
   * Only the first `shownSteps` moves are recorded.
   */
  runEpisode(maxSteps: number, shownSteps: number): number {
    let cell = this.start;
    this.world.markCell(cell, 'active');
    let move = this.choose(cell);
    let total = 0.0;
    let steps = 0;
    while (cell !== this.goal && steps < maxSteps) {
      if (steps === shownSteps) {
        this.world.markCell(cell, 'idle');
        this.t.note('The rest of this episode runs without being shown');
        this.t.pause();
      }
      this.table.mark(this.rowOf[cell], move, 'active');
      let arrived = this.after(cell, move);
      let reward = STEP_REWARD;
      if (this.cliff[arrived]) {
        reward = CLIFF_REWARD;
        this.t.note('Over the edge of the cliff: -100, and back to the start');
        arrived = this.start;
      }
      total += reward;
      steps += 1;
      if (arrived !== cell) {
        this.world.markCell(cell, 'idle');
        if (arrived !== this.goal) {
          this.world.markCell(arrived, 'active');
        }
      }

      // The next move is chosen now, by the same exploring rule, and the update looks at it:
      // state, action, reward, state, action.
      let following = 0;
      let ahead = 0.0;
      if (arrived !== this.goal) {
        following = this.choose(arrived);
        ahead = this.q[arrived][following];
      }
      const target = reward + this.discount * ahead;
      const before = this.q[cell][bestOf(this.q[cell])];
      this.q[cell][move] += this.learningRate * (target - this.q[cell][move]);
      this.table.setReal(this.rowOf[cell], move, this.q[cell][move]);
      if (this.q[cell][bestOf(this.q[cell])] !== before) {
        this.world.setReal(this.world.row(cell), this.world.col(cell), this.q[cell][bestOf(this.q[cell])]);
      }
      this.table.mark(this.rowOf[cell], move, 'idle');
      cell = arrived;
      move = following;
    }
    if (cell !== this.goal) {
      this.world.markCell(cell, 'idle');
    }
    return total;
  }

  /** Bring both tables up to date, given the estimates they showed last. */
  showChanges(shown: number[][]): void {
    for (let cell = 0; cell < this.world.size(); cell++) {
      if (this.rowOf[cell] === -1) {
        continue;
      }
      for (let move = 0; move < 4; move++) {
        if (this.q[cell][move] !== shown[cell][move]) {
          this.table.setReal(this.rowOf[cell], move, this.q[cell][move]);
        }
      }
      const worth = this.q[cell][bestOf(this.q[cell])];
      if (worth !== shown[cell][bestOf(shown[cell])]) {
        this.world.setReal(this.world.row(cell), this.world.col(cell), worth);
      }
    }
  }

  /**
   * Run the episodes. The first `shownSteps` moves are shown one by one, the rest only by what they changed.
   *
   * The tables are brought up to date after episodes 1, 8 and 64, and after the last one. The
   * chart shows the average reward of every ten episodes.
   */
  learn(episodes: number, maxSteps: number, shownSteps: number): void {
    const t = this.t;
    const chart = t.plot('reward', ['reward'], 'episode', 'reward per episode');
    let shown = this.q.map((row) => [...row]);
    let nextReport = 1;
    let total = 0.0;
    t.set('episode', 1);
    for (let episode = 1; episode <= episodes; episode++) {
      total += this.runEpisode(maxSteps, shownSteps);
      t.resume();
      if (episode % 10 === 0) {
        chart.add('reward', episode, total / 10);
        total = 0.0;
      }
      if (episode === nextReport || episode === episodes) {
        t.set('episode', episode);
        this.showChanges(shown);
        shown = this.q.map((row) => [...row]);
        if (episode === 1) {
          t.note('From here on the tables are brought up to date after episodes 8 and 64 and at the end');
        }
        nextReport = 8 * nextReport;
      }
      t.pause(); // the next episode runs, but its steps are not recorded
    }
    t.resume();
  }

  /** Follow the best known move from the start until the goal. Returns the cells passed through. */
  greedyPath(): number[] {
    const path = [this.start];
    const onPath = new Array<boolean>(this.world.size()).fill(false);
    let cell = this.start;
    while (cell !== this.goal) {
      onPath[cell] = true;
      this.world.markCell(cell, 'path');
      const move = bestOf(this.q[cell]);
      this.table.mark(this.rowOf[cell], move, 'path');
      cell = this.after(cell, move);
      if (this.cliff[cell]) {
        this.t.note('The best known moves from the start lead over the cliff: not enough has been learned yet');
        return path;
      }
      if (onPath[cell]) {
        this.t.note('The best known moves from the start go round in a circle: not enough has been learned yet');
        return path;
      }
      path.push(cell);
    }
    this.t.note(`The best known moves from the start reach the goal in ${path.length - 1} steps`);
    return path;
  }
}

interface Input {
  world: GridSpec;
  cliff: [number, number][];
  start: [number, number];
  goal: [number, number];
  discount: number;
  learning_rate: number;
  epsilon: number;
  seed: number;
  episodes: number;
  max_steps: number;
  shown_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const world = t.grid('world', input.world);
  const cliff = new Array<boolean>(world.size()).fill(false);
  for (const [r, c] of input.cliff) {
    cliff[world.cell(r, c)] = true;
  }
  const agent = new Sarsa(
    world,
    world.cell(input.start[0], input.start[1]),
    world.cell(input.goal[0], input.goal[1]),
    cliff,
    input.discount,
    input.learning_rate,
    input.epsilon,
    new Prng(input.seed),
    t,
  );
  agent.learn(input.episodes, input.max_steps, input.shown_steps);
  agent.greedyPath();
}
