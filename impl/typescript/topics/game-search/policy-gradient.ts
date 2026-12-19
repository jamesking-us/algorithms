// Policy gradient (REINFORCE): keep a preference for every move in every cell, turn the preferences into
// probabilities with a softmax, walk whole episodes by sampling from them, and after each episode push the
// preference of every move made up or down in proportion to the return that followed it.
import { Prng, fmath, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

const ARROWS = ['↑', '→', '↓', '←']; // the four moves, in the order of the table's columns
const ROW_STEP = [-1, 0, 1, 0];
const COL_STEP = [0, 1, 0, -1];

/** Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow. */
function softmax(preferences: number[]): number[] {
  let top = preferences[0];
  for (const value of preferences) {
    if (value > top) {
      top = value;
    }
  }
  const weights = preferences.map((value) => fmath.exp(value - top));
  let total = 0.0;
  for (const weight of weights) {
    total += weight;
  }
  return weights.map((weight) => weight / total);
}

/** The move whose slice of [0, 1) contains u, the slices being as wide as the probabilities. */
function sample(probabilities: number[], u: number): number {
  let edge = 0.0;
  for (let move = 0; move < probabilities.length - 1; move++) {
    edge += probabilities[move];
    if (u < edge) {
      return move;
    }
  }
  return probabilities.length - 1;
}

/** The return after each step: its reward plus the discounted return of the rest of the episode. */
function returnsOf(rewards: number[], discount: number): number[] {
  const result = new Array<number>(rewards.length).fill(0.0);
  let after = 0.0;
  for (let step = rewards.length - 1; step >= 0; step--) {
    after = rewards[step] + discount * after;
    result[step] = after;
  }
  return result;
}

/** A probability as a whole number of percent, rounded to the nearest. */
function percent(probability: number): number {
  return Math.trunc(probability * 100.0 + 0.5);
}

/** A value rounded to two decimal places, for showing. */
function twoPlaces(value: number): number {
  if (value < 0) {
    return -Math.trunc(-value * 100.0 + 0.5) / 100.0;
  }
  return Math.trunc(value * 100.0 + 0.5) / 100.0;
}

/** The position of the largest value, the first of them if several are equal. */
function bestOf(values: number[]): number {
  let best = 0;
  for (let move = 1; move < values.length; move++) {
    if (values[move] > values[best]) {
      best = move;
    }
  }
  return best;
}

/**
 * An agent in a grid world whose only knowledge is a table of preferences, one per move per cell.
 *
 * Every move earns the step reward (a cost, when it is negative), reaching the goal earns the goal
 * reward as well and ends the episode. A move into a wall or off the grid leaves the agent where it is.
 */
class Reinforce {
  readonly world: TracedGrid;
  readonly start: number;
  readonly goal: number;
  readonly stepReward: number;
  readonly goalReward: number;
  readonly discount: number;
  readonly learningRate: number;
  readonly useBaseline: boolean;
  readonly prng: Prng;
  readonly t: Tracer;
  readonly preference: number[][] = [];
  baseline = 0.0; // the average of the returns seen in earlier episodes
  seen = 0; // how many returns that average is over
  readonly rowOf: number[];
  readonly table: TracedGrid;
  readonly shown: number[][] = []; // the percentages the table shows
  readonly shownArrow: number[];

  constructor(
    world: TracedGrid,
    start: number,
    goal: number,
    stepReward: number,
    goalReward: number,
    discount: number,
    learningRate: number,
    useBaseline: boolean,
    prng: Prng,
    t: Tracer,
  ) {
    this.world = world;
    this.start = start;
    this.goal = goal;
    this.stepReward = stepReward;
    this.goalReward = goalReward;
    this.discount = discount;
    this.learningRate = learningRate;
    this.useBaseline = useBaseline;
    this.prng = prng;
    this.t = t;
    for (let cell = 0; cell < world.size(); cell++) {
      this.preference.push([0.0, 0.0, 0.0, 0.0]);
    }
    // The table has a row for every cell in which the agent has a choice to make.
    this.rowOf = new Array<number>(world.size()).fill(-1);
    const labels: string[] = [];
    for (let cell = 0; cell < world.size(); cell++) {
      if (cell !== goal && !world.isWall(world.row(cell), world.col(cell))) {
        this.rowOf[cell] = labels.length;
        labels.push(`${world.row(cell)},${world.col(cell)}`);
      }
    }
    this.table = t.table('policy', labels, ARROWS);
    for (let cell = 0; cell < world.size(); cell++) {
      this.shown.push([-1, -1, -1, -1]);
    }
    this.shownArrow = new Array<number>(world.size()).fill(-1);
    world.markCell(goal, 'target');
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

  /** Walk from the start, sampling every move from the policy, until the goal or the step limit.
   * Returns the cells stood in, the moves made there and the rewards they earned. */
  runEpisode(maxSteps: number): [number[], number[], number[]] {
    const cells: number[] = [];
    const moves: number[] = [];
    const rewards: number[] = [];
    let cell = this.start;
    this.world.markCell(cell, 'active');
    while (cell !== this.goal && moves.length < maxSteps) {
      const move = sample(softmax(this.preference[cell]), this.prng.nextDouble());
      const arrived = this.after(cell, move);
      cells.push(cell);
      moves.push(move);
      rewards.push(this.stepReward + (arrived === this.goal ? this.goalReward : 0.0));
      if (arrived !== cell) {
        this.world.markCell(cell, 'idle');
        this.world.markCell(arrived, 'active');
      }
      cell = arrived;
    }
    this.world.markCell(cell, cell === this.goal ? 'target' : 'idle');
    return [cells, moves, rewards];
  }

  /** The REINFORCE update. For every step of the episode, move the preferences of its cell along the
   * gradient of log(probability of the move made), scaled by the return that followed, less the baseline. */
  learnFrom(cells: number[], moves: number[], rewards: number[]): void {
    const returns = returnsOf(rewards, this.discount);
    const baseline = this.useBaseline ? this.baseline : 0.0;
    for (let step = 0; step < moves.length; step++) {
      const cell = cells[step];
      const probabilities = softmax(this.preference[cell]);
      const signal = returns[step] - baseline;
      for (let move = 0; move < 4; move++) {
        // d log p(made) / d preference(move) is 1 - p for the move made and -p for the others.
        const gradient = (move === moves[step] ? 1.0 : 0.0) - probabilities[move];
        this.preference[cell][move] += this.learningRate * signal * gradient;
      }
    }
    for (const value of returns) {
      this.seen += 1;
      this.baseline += (value - this.baseline) / this.seen;
    }
  }

  /** Bring the table of probabilities and the arrows on the grid up to date. */
  show(): void {
    for (let cell = 0; cell < this.world.size(); cell++) {
      if (this.rowOf[cell] === -1) {
        continue;
      }
      const probabilities = softmax(this.preference[cell]);
      for (let move = 0; move < 4; move++) {
        if (percent(probabilities[move]) !== this.shown[cell][move]) {
          this.shown[cell][move] = percent(probabilities[move]);
          this.table.set(this.rowOf[cell], move, this.shown[cell][move]);
        }
      }
      const likeliest = bestOf(probabilities);
      if (likeliest !== this.shownArrow[cell]) {
        this.shownArrow[cell] = likeliest;
        this.world.setText(this.world.row(cell), this.world.col(cell), ARROWS[likeliest]);
      }
    }
  }

  /** Run the episodes. The first is shown move by move; after that the table is brought up to date after
   * episodes 4, 16, 64 and so on, and the chart gets the average return of every `chartEvery` episodes. */
  train(episodes: number, maxSteps: number, chartEvery: number): void {
    const t = this.t;
    const chart = t.plot('return', ['average return'], 'episode', 'return per episode');
    this.show();
    let nextReport = 1;
    let total = 0.0;
    t.set('episode', 1);
    for (let episode = 1; episode <= episodes; episode++) {
      const [cells, moves, rewards] = this.runEpisode(maxSteps);
      for (const reward of rewards) {
        total += reward;
      }
      if (episode === 1) {
        t.note(
          `The episode ended after ${moves.length} moves. Now every move made is pushed up or down ` +
            'by the return that followed it',
        );
      }
      this.learnFrom(cells, moves, rewards);
      t.resume(); // if it was paused: what follows is recorded
      if (episode % chartEvery === 0) {
        chart.add('average return', episode, total / chartEvery);
        total = 0.0;
      }
      if (episode === nextReport || episode === episodes) {
        t.set('episode', episode);
        if (this.useBaseline) {
          t.set('baseline', twoPlaces(this.baseline));
        }
        this.show();
        if (episode === 1 && episodes > 1) {
          t.note(
            'Later episodes repeat exactly this. From here on the table is brought up to date ' +
              'after episodes 4, 16, 64 and so on',
          );
        }
        nextReport = 4 * nextReport;
      }
      if (episode < episodes) {
        t.pause(); // the next episode runs, but its moves are not recorded
      }
    }
  }

  /** Follow the likeliest move from the start until the goal. Returns the cells passed through. */
  likeliestPath(): number[] {
    const path = [this.start];
    const onPath = new Array<boolean>(this.world.size()).fill(false);
    let cell = this.start;
    while (cell !== this.goal) {
      onPath[cell] = true;
      this.world.markCell(cell, 'path');
      const move = bestOf(softmax(this.preference[cell]));
      this.table.mark(this.rowOf[cell], move, 'path');
      cell = this.after(cell, move);
      if (onPath[cell]) {
        this.t.note('The likeliest moves from the start never reach the goal');
        return path;
      }
      path.push(cell);
    }
    this.t.note(`The likeliest moves from the start reach the goal in ${path.length - 1} steps`);
    return path;
  }
}

interface Input {
  world: GridSpec;
  start: [number, number];
  goal: [number, number];
  step_reward: number;
  goal_reward: number;
  discount: number;
  learning_rate: number;
  baseline: boolean;
  seed: number;
  episodes: number;
  max_steps: number;
  chart_every: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Agent');
  t.legend('target', 'Goal');
  t.legend('path', 'Likeliest moves');
  const world = t.grid('world', input.world);
  const agent = new Reinforce(
    world,
    world.cell(input.start[0], input.start[1]),
    world.cell(input.goal[0], input.goal[1]),
    input.step_reward,
    input.goal_reward,
    input.discount,
    input.learning_rate,
    input.baseline,
    new Prng(input.seed),
    t,
  );
  agent.train(input.episodes, input.max_steps, input.chart_every);
  agent.likeliestPath();
}
