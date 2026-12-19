// One-step actor-critic: learn a policy (the actor) and an estimate of how good each state is (the critic)
// together. After every single move the critic compares what it expected with the reward received plus what
// it expects from the next state; that difference, the temporal-difference error, corrects the critic and
// tells the actor whether the move was better or worse than usual. REINFORCE, which waits for the end of the
// episode and uses the whole return, is included for comparison.
import { Prng, fmath, type GridSpec, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const ARROWS = ['↑', '→', '↓', '←']; // the four moves, in the order of the preferences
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

/** A value rounded to two decimal places, for showing. */
function twoPlaces(value: number): number {
  if (value < 0) {
    return -Math.trunc(-value * 100.0 + 0.5) / 100.0;
  }
  return Math.trunc(value * 100.0 + 0.5) / 100.0;
}

/**
 * An agent in a grid world. Every move earns the step reward (a cost, when it is negative) and
 * reaching the goal ends the episode. A move into a wall or off the grid leaves the agent where it is.
 *
 * The actor is a table of preferences, one per move per cell, turned into probabilities by a softmax.
 * The critic is a table with one number per cell: the return it expects from there on.
 */
class Agent {
  readonly world: TracedGrid;
  readonly start: number;
  readonly goal: number;
  readonly stepReward: number;
  readonly discount: number;
  readonly actorRate: number;
  readonly criticRate: number;
  readonly prng: Prng;
  readonly preference: number[][] = [];
  readonly value: number[]; // the critic; the goal's entry stays 0

  constructor(
    world: TracedGrid,
    start: number,
    goal: number,
    stepReward: number,
    discount: number,
    actorRate: number,
    criticRate: number,
    prng: Prng,
  ) {
    this.world = world;
    this.start = start;
    this.goal = goal;
    this.stepReward = stepReward;
    this.discount = discount;
    this.actorRate = actorRate;
    this.criticRate = criticRate;
    this.prng = prng;
    for (let cell = 0; cell < world.size(); cell++) {
      this.preference.push([0.0, 0.0, 0.0, 0.0]);
    }
    this.value = new Array<number>(world.size()).fill(0.0);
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

  /** Move the preferences of a cell along the gradient of log(probability of the move made),
   * scaled by a signal that says how good the move turned out to be. */
  reinforce(cell: number, move: number, signal: number): void {
    const probabilities = softmax(this.preference[cell]);
    for (let other = 0; other < 4; other++) {
      // d log p(made) / d preference(other) is 1 - p for the move made and -p for the others.
      const gradient = (other === move ? 1.0 : 0.0) - probabilities[other];
      this.preference[cell][other] += this.actorRate * signal * gradient;
    }
  }

  /** One episode in which both tables are updated after every move. Returns the episode's return. */
  actorCriticEpisode(maxSteps: number, watcher: Display | null): number {
    let cell = this.start;
    let total = 0.0;
    let steps = 0;
    while (cell !== this.goal && steps < maxSteps) {
      const move = sample(softmax(this.preference[cell]), this.prng.nextDouble());
      const arrived = this.after(cell, move);
      // The temporal-difference error: the reward plus what the critic expects next, less what it expected.
      const error = this.stepReward + this.discount * this.value[arrived] - this.value[cell];
      this.value[cell] += this.criticRate * error;
      this.reinforce(cell, move, error);
      total += this.stepReward;
      steps += 1;
      if (watcher !== null) {
        watcher.moved(cell, arrived, error);
      }
      cell = arrived;
    }
    return total;
  }

  /** One episode of REINFORCE: walk to the end first, then update every move made by the return
   * that followed it. Returns the episode's return. */
  reinforceEpisode(maxSteps: number, watcher: Display | null): number {
    const cells: number[] = [];
    const moves: number[] = [];
    let cell = this.start;
    while (cell !== this.goal && moves.length < maxSteps) {
      const move = sample(softmax(this.preference[cell]), this.prng.nextDouble());
      const arrived = this.after(cell, move);
      cells.push(cell);
      moves.push(move);
      if (watcher !== null) {
        watcher.moved(cell, arrived, 0.0);
      }
      cell = arrived;
    }
    let after = 0.0;
    const returns = new Array<number>(moves.length).fill(0.0);
    for (let step = moves.length - 1; step >= 0; step--) {
      after = this.stepReward + this.discount * after;
      returns[step] = after;
    }
    for (let step = 0; step < moves.length; step++) {
      this.reinforce(cells[step], moves[step], returns[step]);
    }
    return this.stepReward * moves.length;
  }
}

/** The pictures of one agent: its likeliest move in every cell and, for actor-critic, the critic's values. */
class Display {
  readonly agent: Agent;
  readonly world: TracedGrid;
  readonly critic: TracedGrid | null;
  readonly t: Tracer;
  readonly arrow: number[];
  at: number; // where the agent is in the episode that is shown in full

  constructor(agent: Agent, world: TracedGrid, critic: TracedGrid | null, t: Tracer) {
    this.agent = agent;
    this.world = world;
    this.critic = critic;
    this.t = t;
    this.arrow = new Array<number>(world.size()).fill(-1);
    this.at = agent.start;
  }

  /** One move of the episode that is shown in full: where the agent went and, for actor-critic,
   * the error the critic found and the value it corrected. */
  moved(cell: number, arrived: number, error: number): void {
    const world = this.world;
    if (this.critic !== null) {
      this.t.set('TD error', twoPlaces(error));
      this.critic.setReal(world.row(cell), world.col(cell), twoPlaces(this.agent.value[cell]));
    }
    if (arrived !== cell) {
      world.markCell(cell, 'idle');
      world.markCell(arrived, arrived === this.agent.goal ? 'target' : 'active');
      this.at = arrived;
    }
  }

  /** Take the agent off the grid when the episode shown in full is over. */
  clearWalk(): void {
    if (this.at !== this.agent.goal) {
      this.world.markCell(this.at, 'idle');
    }
    if (this.critic !== null) {
      this.t.set('TD error', null);
    }
  }

  show(): void {
    const agent = this.agent;
    const world = this.world;
    for (let cell = 0; cell < world.size(); cell++) {
      const r = world.row(cell);
      const c = world.col(cell);
      if (world.isWall(r, c) || cell === agent.goal) {
        continue;
      }
      const likeliest = bestOf(softmax(agent.preference[cell]));
      if (likeliest !== this.arrow[cell]) {
        this.arrow[cell] = likeliest;
        world.setText(r, c, ARROWS[likeliest]);
      }
      if (this.critic !== null) {
        this.critic.setReal(r, c, twoPlaces(agent.value[cell]));
      }
    }
  }
}

/** Run the episodes and chart the average return of every `chartEvery` of them. With a display, the
 * first episode is shown move by move and the tables after episodes 4, 16, 64 and so on.
 * Returns the charted averages. */
function train(
  agent: Agent,
  method: string,
  episodes: number,
  maxSteps: number,
  chartEvery: number,
  chart: TracedPlot,
  display: Display | null,
  t: Tracer,
): number[] {
  const averages: number[] = [];
  let total = 0.0;
  let nextReport = 1;
  if (display !== null) {
    display.show();
    t.set('episode', 1);
  }
  for (let episode = 1; episode <= episodes; episode++) {
    const watcher = episode === 1 ? display : null;
    if (watcher !== null) {
      watcher.world.markCell(agent.start, 'active');
    }
    if (method === 'actor-critic') {
      total += agent.actorCriticEpisode(maxSteps, watcher);
    } else {
      total += agent.reinforceEpisode(maxSteps, watcher);
    }
    if (episode % chartEvery === 0) {
      averages.push(total / chartEvery);
      chart.add(method, episode, averages[averages.length - 1]);
      total = 0.0;
    }
    if (display !== null && (episode === nextReport || episode === episodes)) {
      t.set('episode', episode);
      display.show();
      if (episode === 1) {
        display.clearWalk();
      }
      if (episode === 1 && episodes > 1) {
        t.note(
          'Later episodes repeat exactly this. From here on the tables are brought up to date ' +
            'after episodes 4, 16, 64 and so on',
        );
      }
      nextReport = 4 * nextReport;
    }
  }
  return averages;
}

/** Follow the likeliest move from the start. Returns the number of steps to the goal, or -1 if
 * the moves go round in a circle. */
function likeliestPath(agent: Agent, world: TracedGrid, t: Tracer): number {
  const onPath = new Array<boolean>(world.size()).fill(false);
  let cell = agent.start;
  let steps = 0;
  while (cell !== agent.goal) {
    onPath[cell] = true;
    world.markCell(cell, 'path');
    cell = agent.after(cell, bestOf(softmax(agent.preference[cell])));
    if (onPath[cell]) {
      t.note('The likeliest moves from the start never reach the goal');
      return -1;
    }
    steps += 1;
  }
  t.note(`The likeliest moves from the start reach the goal in ${steps} steps`);
  return steps;
}

interface Input {
  methods: string[];
  world: GridSpec;
  start: [number, number];
  goal: [number, number];
  step_reward: number;
  discount: number;
  actor_rate: number;
  critic_rate: number;
  seed: number;
  episodes: number;
  max_steps: number;
  chart_every: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Agent');
  t.legend('target', 'Goal');
  t.legend('path', 'Likeliest moves');
  const methods = input.methods;
  const world = t.grid('policy', input.world);
  const start = world.cell(input.start[0], input.start[1]);
  const goal = world.cell(input.goal[0], input.goal[1]);
  world.markCell(goal, 'target');
  let critic: TracedGrid | null = null;
  if (methods[methods.length - 1] === 'actor-critic') {
    critic = t.grid('critic', input.world);
    critic.markCell(goal, 'target');
  }
  const chart = t.plot('return', methods, 'episode', 'return per episode');
  methods.forEach((method, k) => {
    // Every method starts from the same seed. Only the last one listed is shown in the grids.
    const agent = new Agent(
      world,
      start,
      goal,
      input.step_reward,
      input.discount,
      input.actor_rate,
      input.critic_rate,
      new Prng(input.seed),
    );
    const last = k === methods.length - 1;
    train(agent, method, input.episodes, input.max_steps, input.chart_every, chart, last ? new Display(agent, world, critic, t) : null, t);
    if (last) {
      likeliestPath(agent, world, t);
    }
  });
}
