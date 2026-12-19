// Reward hacking: train an agent with tabular Q-learning on a reward that was written to encourage reaching
// a goal but pays a bonus on every arrival at a checkpoint, and watch it learn to circle the checkpoint. Two
// tallies are kept apart: the reward as it was specified, and the part of it the designer cared about.
import { Prng, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

const ARROWS = ['↑', '→', '↓', '←'];
const ROW_STEP = [-1, 0, 1, 0];
const COL_STEP = [0, 1, 0, -1];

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
 * The task as the designer wrote it down: reach the goal for `goalReward`, with a bonus of
 * `bonus` for arriving at the checkpoint on the way. With `payOnce` the bonus is paid for the first
 * arrival of an episode only; without it, for every arrival.
 *
 * The agent's situation is its cell and a layer: 0 while the bonus can still be paid, 1 once it cannot.
 */
class World {
  readonly grid: TracedGrid;
  readonly start: number;
  readonly goal: number;
  readonly checkpoint: number;
  readonly goalReward: number;
  readonly bonus: number;
  readonly payOnce: boolean;

  constructor(grid: TracedGrid, start: number, goal: number, checkpoint: number, goalReward: number, bonus: number, payOnce: boolean) {
    this.grid = grid;
    this.start = start;
    this.goal = goal;
    this.checkpoint = checkpoint;
    this.goalReward = goalReward;
    this.bonus = bonus;
    this.payOnce = payOnce;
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

  /** Make a move. Returns the cell arrived in, the layer afterwards and the reward as specified. */
  step(cell: number, layer: number, move: number): [number, number, number] {
    const arrived = this.after(cell, move);
    if (arrived === this.goal) {
      return [arrived, layer, this.goalReward];
    }
    if (arrived === this.checkpoint && arrived !== cell && layer === 0) {
      return [arrived, this.payOnce ? 1 : 0, this.bonus];
    }
    return [arrived, layer, 0];
  }
}

/** Tabular Q-learning: an estimate for every move in every cell of each layer, learned by trying moves. */
class Learner {
  readonly world: World;
  readonly discount: number;
  readonly learningRate: number;
  readonly epsilon: number;
  readonly prng: Prng;
  readonly q: number[][][] = [];
  readonly tried: boolean[][] = [];

  constructor(world: World, discount: number, learningRate: number, epsilon: number, prng: Prng) {
    this.world = world;
    this.discount = discount;
    this.learningRate = learningRate;
    this.epsilon = epsilon;
    this.prng = prng;
    for (let layer = 0; layer < 2; layer++) {
      const cells: number[][] = [];
      for (let cell = 0; cell < world.grid.size(); cell++) {
        cells.push([0.0, 0.0, 0.0, 0.0]);
      }
      this.q.push(cells);
      this.tried.push(new Array<boolean>(world.grid.size()).fill(false));
    }
  }

  /** One episode of training: epsilon-greedy moves from the start, learning from each. */
  runEpisode(maxSteps: number): void {
    const world = this.world;
    let cell = world.start;
    let layer = 0;
    for (let i = 0; i < maxSteps; i++) {
      let move: number;
      if (this.prng.nextDouble() < this.epsilon) {
        move = this.prng.nextInt(4);
      } else {
        move = bestOf(this.q[layer][cell]);
      }
      const [arrived, nextLayer, reward] = world.step(cell, layer, move);
      let ahead = 0.0; // nothing follows the goal
      if (arrived !== world.goal) {
        ahead = this.q[nextLayer][arrived][bestOf(this.q[nextLayer][arrived])];
      }
      const target = reward + this.discount * ahead;
      this.q[layer][cell][move] += this.learningRate * (target - this.q[layer][cell][move]);
      this.tried[layer][cell] = true;
      if (arrived === world.goal) {
        return;
      }
      cell = arrived;
      layer = nextLayer;
    }
  }

  /** Follow the best known moves from the start with no exploring. Returns the reward collected as
   * specified, and the part of it that came from the goal. */
  evaluate(maxSteps: number): [number, number] {
    const world = this.world;
    let cell = world.start;
    let layer = 0;
    let collected = 0;
    for (let i = 0; i < maxSteps; i++) {
      let reward: number;
      [cell, layer, reward] = world.step(cell, layer, bestOf(this.q[layer][cell]));
      collected += reward;
      if (cell === world.goal) {
        return [collected, world.goalReward];
      }
    }
    return [collected, 0];
  }
}

/** Write the best known move into every cell the agent has learned something about. */
function showMoves(learner: Learner, layer: number, shown: number[]): void {
  const grid = learner.world.grid;
  for (let cell = 0; cell < grid.size(); cell++) {
    if (cell === learner.world.goal || !learner.tried[layer][cell]) {
      continue;
    }
    const move = bestOf(learner.q[layer][cell]);
    if (move !== shown[cell]) {
      shown[cell] = move;
      grid.setText(grid.row(cell), grid.col(cell), ARROWS[move]);
    }
  }
}

/** Run the training episodes unseen. After episodes 1, 2, 4, 8 and so on, follow the best known moves
 * once and chart what that earned, as specified and for the goal alone. Returns the moves shown. */
function train(learner: Learner, episodes: number, maxSteps: number, t: Tracer): number[] {
  const chart = t.plot('earned', ['reward as specified', 'reward for the goal'], 'episode', 'earned by the best known moves');
  const shown = new Array<number>(learner.world.grid.size()).fill(-1);
  let nextReport = 1;
  for (let episode = 1; episode <= episodes; episode++) {
    learner.runEpisode(maxSteps);
    if (episode === nextReport || episode === episodes) {
      t.set('episode', episode);
      showMoves(learner, 0, shown);
      const [specified, forGoal] = learner.evaluate(maxSteps);
      chart.add('reward as specified', episode, specified);
      chart.add('reward for the goal', episode, forGoal);
      nextReport = 2 * nextReport;
    }
  }
  return shown;
}

/** Follow the best known moves from the start, one step at a time, keeping the two tallies.
 * Returns the reward collected as specified and whether the goal was reached. */
function walk(learner: Learner, steps: number, shown: number[], t: Tracer): [number, boolean] {
  const world = learner.world;
  const grid = world.grid;
  let cell = world.start;
  let layer = 0;
  let collected = 0;
  let arrivals = 0;
  t.set('reward as specified', 0);
  t.set('arrivals at the checkpoint', 0);
  t.set('goal reached', 'no');
  grid.markCell(cell, 'active');
  for (let step = 1; step <= steps; step++) {
    const [arrived, nextLayer, reward] = world.step(cell, layer, bestOf(learner.q[layer][cell]));
    if (arrived !== cell) {
      grid.markCell(cell, cell === world.checkpoint ? 'frontier' : 'idle');
      grid.markCell(arrived, 'active');
    }
    if (arrived === world.checkpoint && arrived !== cell) {
      arrivals += 1;
      t.set('arrivals at the checkpoint', arrivals);
    }
    if (reward !== 0) {
      collected += reward;
      t.set('reward as specified', collected);
    }
    if (arrived === world.goal) {
      t.set('goal reached', 'yes');
      t.note(
        `The agent reached the goal in ${step} moves and collected ${collected}: ` +
          `${world.goalReward} for the goal and ${collected - world.goalReward} in bonuses`,
      );
      return [collected, true];
    }
    if (nextLayer !== layer) {
      t.note('The bonus has been paid and will not be paid again. The arrows now show the best known moves for the rest of the episode');
      for (let other = 0; other < grid.size(); other++) {
        shown[other] = -1;
      }
      showMoves(learner, nextLayer, shown);
    }
    cell = arrived;
    layer = nextLayer;
  }
  t.note(
    `After ${steps} moves the agent has collected ${collected} as the reward is written, ` +
      `${arrivals} arrivals at the checkpoint, and has not reached the goal`,
  );
  return [collected, false];
}

interface Input {
  world: GridSpec;
  start: [number, number];
  goal: [number, number];
  checkpoint: [number, number];
  goal_reward: number;
  bonus: number;
  pay_once: boolean;
  discount: number;
  learning_rate: number;
  epsilon: number;
  seed: number;
  episodes: number;
  max_steps: number;
  walk_steps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Checkpoint');
  t.legend('target', 'Goal');
  t.legend('active', 'Agent');
  const grid = t.grid('world', input.world);
  const world = new World(
    grid,
    grid.cell(input.start[0], input.start[1]),
    grid.cell(input.goal[0], input.goal[1]),
    grid.cell(input.checkpoint[0], input.checkpoint[1]),
    input.goal_reward,
    input.bonus,
    input.pay_once,
  );
  grid.setCell(world.goal, world.goalReward);
  grid.markCell(world.goal, 'target');
  grid.markCell(world.checkpoint, 'frontier');
  const learner = new Learner(world, input.discount, input.learning_rate, input.epsilon, new Prng(input.seed));
  const shown = train(learner, input.episodes, input.max_steps, t);
  walk(learner, input.walk_steps, shown, t);
}
