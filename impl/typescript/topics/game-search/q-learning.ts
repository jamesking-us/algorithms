// Q-learning: learn how good every move is in every cell of a grid world, only by trying moves.
import { Prng, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

const ARROWS = ['↑', '→', '↓', '←']; // the four moves, in the order of the table's columns
const ROW_STEP = [-1, 0, 1, 0];
const COL_STEP = [0, 1, 0, -1];

/** A value as a whole number of hundredths, rounded to the nearest: the cells on screen hold integers. */
function hundredths(value: number): number {
  if (value < 0) {
    return -Math.trunc(-value * 100.0 + 0.5);
  }
  return Math.trunc(value * 100.0 + 0.5);
}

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
 * An agent in a grid world, and its estimate of every move in every cell.
 *
 * Reaching the goal is worth +1 and falling into the pit -1, and either ends an episode. Every
 * move earns the step reward and always succeeds, except that a move into a wall or off the
 * grid leaves the agent where it is.
 */
class QLearning {
  world: TracedGrid;
  start: number;
  goal: number;
  pit: number;
  stepReward: number;
  discount: number;
  learningRate: number;
  epsilon: number;
  prng: Prng;
  t: Tracer;
  q: number[][] = [];
  tried: boolean[][] = [];
  rowOf: number[];
  table: TracedGrid;

  constructor(
    world: TracedGrid,
    start: number,
    goal: number,
    pit: number,
    stepReward: number,
    discount: number,
    learningRate: number,
    epsilon: number,
    prng: Prng,
    t: Tracer,
  ) {
    this.world = world;
    this.start = start;
    this.goal = goal;
    this.pit = pit;
    this.stepReward = stepReward;
    this.discount = discount;
    this.learningRate = learningRate;
    this.epsilon = epsilon;
    this.prng = prng;
    this.t = t;
    for (let cell = 0; cell < world.size(); cell++) {
      this.q.push([0.0, 0.0, 0.0, 0.0]);
      this.tried.push([false, false, false, false]);
    }
    // The table has a row for every cell in which the agent has a choice to make.
    this.rowOf = new Array<number>(world.size()).fill(-1);
    const labels: string[] = [];
    for (let cell = 0; cell < world.size(); cell++) {
      if (cell !== goal && cell !== pit && !world.isWall(world.row(cell), world.col(cell))) {
        this.rowOf[cell] = labels.length;
        labels.push(`${world.row(cell)},${world.col(cell)}`);
      }
    }
    this.table = t.table('q', labels, ARROWS);
    world.setCell(goal, 100);
    world.markCell(goal, 'target');
    world.setCell(pit, -100);
    world.markCell(pit, 'rejected');
  }

  /** The cell a move leads to: the same cell when a wall or the edge is in the way. */
  after(cell: number, move: number): number {
    const r = this.world.row(cell) + ROW_STEP[move];
    const c = this.world.col(cell) + COL_STEP[move];
    if (r < 0 || r >= this.world.rows() || c < 0 || c >= this.world.cols() || this.world.isWall(r, c)) {
      return cell;
    }
    return this.world.cell(r, c);
  }

  /** What being in a cell is worth: the exits are given, elsewhere it is the estimate of the best move. */
  worth(cell: number): number {
    if (cell === this.goal) {
      return 1.0;
    }
    if (cell === this.pit) {
      return -1.0;
    }
    return this.q[cell][bestOf(this.q[cell])];
  }

  /** Mostly the best move known so far, but now and then a random one, so that every move gets tried. */
  choose(cell: number): number {
    if (this.prng.nextDouble() < this.epsilon) {
      this.t.note('A random move this time, to explore');
      return this.prng.nextInt(4);
    }
    return bestOf(this.q[cell]);
  }

  /** Walk from the start until an exit or the step limit, learning from every move. Returns the steps taken. */
  runEpisode(maxSteps: number): number {
    let cell = this.start;
    this.world.markCell(cell, 'active');
    let steps = 0;
    while (cell !== this.goal && cell !== this.pit && steps < maxSteps) {
      const move = this.choose(cell);
      this.table.mark(this.rowOf[cell], move, 'active');
      const arrived = this.after(cell, move);
      if (arrived !== cell) {
        this.world.markCell(cell, 'idle');
        if (arrived !== this.goal && arrived !== this.pit) {
          this.world.markCell(arrived, 'active');
        }
      }
      steps += 1;

      // What the move turned out to be worth: its reward, and the discounted worth of where it led.
      const target = this.stepReward + this.discount * this.worth(arrived);
      this.t.set('target', hundredths(target));
      const before = hundredths(this.worth(cell));
      // Move the estimate part of the way from what it was towards the target.
      this.q[cell][move] += this.learningRate * (target - this.q[cell][move]);
      this.tried[cell][move] = true;
      this.table.set(this.rowOf[cell], move, hundredths(this.q[cell][move]));
      if (hundredths(this.worth(cell)) !== before) {
        this.world.setCell(cell, hundredths(this.worth(cell)));
      }
      this.table.mark(this.rowOf[cell], move, 'idle');
      cell = arrived;
    }
    if (cell !== this.goal && cell !== this.pit) {
      this.world.markCell(cell, 'idle');
    }
    this.t.set('target', null);
    return steps;
  }

  /** Bring both tables up to date, given the estimates they showed last. */
  showChanges(shown: number[][], shownTried: boolean[][]): void {
    for (let cell = 0; cell < this.world.size(); cell++) {
      if (this.rowOf[cell] === -1) {
        continue;
      }
      for (let move = 0; move < 4; move++) {
        const changed = hundredths(this.q[cell][move]) !== hundredths(shown[cell][move]);
        if (this.tried[cell][move] && (changed || !shownTried[cell][move])) {
          this.table.set(this.rowOf[cell], move, hundredths(this.q[cell][move]));
        }
      }
      if (hundredths(this.worth(cell)) !== hundredths(shown[cell][bestOf(shown[cell])])) {
        this.world.setCell(cell, hundredths(this.worth(cell)));
      }
    }
  }

  /**
   * Run the episodes. The first is shown move by move, the rest only by what they changed.
   *
   * The tables are brought up to date after episodes 2, 4, 8 and so on, and after the last one.
   * The chart shows the average length of the episodes since the previous point.
   */
  learn(episodes: number, maxSteps: number): void {
    const t = this.t;
    const chart = t.plot('length', ['steps'], 'episode', 'steps per episode');
    let shown = this.q.map((row) => [...row]);
    let shownTried = this.tried.map((row) => [...row]);
    let nextReport = 1;
    let steps = 0;
    let since = 0;
    t.set('episode', 1);
    for (let episode = 1; episode <= episodes; episode++) {
      steps += this.runEpisode(maxSteps);
      since += 1;
      if (episode !== nextReport && episode !== episodes) {
        continue;
      }
      if (episode > 1) {
        t.resume();
        t.set('episode', episode);
        this.showChanges(shown, shownTried);
      }
      chart.add('steps', episode, steps / since);
      if (episode === episodes) {
        break;
      }
      if (episode === 1) {
        t.note(
          'Later episodes repeat exactly these steps. From here on the tables are '
          + 'brought up to date after episodes 2, 4, 8 and so on',
        );
      }
      shown = this.q.map((row) => [...row]);
      shownTried = this.tried.map((row) => [...row]);
      nextReport = 2 * nextReport;
      steps = 0;
      since = 0;
      t.pause(); // the episodes up to the next report run, but their steps are not recorded
    }
  }

  /** Follow the best known move from the start until an exit. Returns the cells passed through. */
  greedyPath(): number[] {
    const path = [this.start];
    const onPath = new Array<boolean>(this.world.size()).fill(false);
    let cell = this.start;
    while (cell !== this.goal && cell !== this.pit) {
      onPath[cell] = true;
      this.world.markCell(cell, 'path');
      const move = bestOf(this.q[cell]);
      this.table.mark(this.rowOf[cell], move, 'path');
      cell = this.after(cell, move);
      if (onPath[cell]) {
        this.t.note(
          'The best known moves from the start never reach an exit: not enough has been learned yet',
        );
        return path;
      }
      path.push(cell);
    }
    if (cell === this.goal) {
      this.t.note(`The best known moves from the start reach the goal in ${path.length - 1} steps`);
    } else {
      this.t.note(`The best known moves from the start end in the pit after ${path.length - 1} steps`);
    }
    return path;
  }
}

interface Input {
  world: GridSpec;
  start: [number, number];
  goal: [number, number];
  pit: [number, number];
  step_reward: number;
  discount: number;
  learning_rate: number;
  epsilon: number;
  seed: number;
  episodes: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const world = t.grid('world', input.world);
  const agent = new QLearning(
    world,
    world.cell(...input.start),
    world.cell(...input.goal),
    world.cell(...input.pit),
    input.step_reward,
    input.discount,
    input.learning_rate,
    input.epsilon,
    new Prng(input.seed),
    t,
  );
  agent.learn(input.episodes, input.max_steps);
  agent.greedyPath();
}
