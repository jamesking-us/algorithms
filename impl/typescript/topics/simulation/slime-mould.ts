// Slime mould simulation: many simple agents that follow and lay a chemical trail, after Jeff Jones's
// model of Physarum polycephalum.
//
// Each agent has a position and a heading. Every step it reads the trail at three sensors, ahead and to
// either side, turns towards the strongest, moves one cell forward and deposits trail where it lands.
// Then the trail spreads to neighbouring cells and fades. Agents reinforce the paths other agents made,
// and unused paths evaporate: a network of trails appears and then prunes itself. Food cells give off
// trail of their own, which pulls the network towards them.
import { Prng, fmath, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const TAU = 6.283185307179586;
const HEADINGS = 16; // an agent faces one of sixteen directions, 22.5 degrees apart
const TRACKED = 8; // how many of the agents are drawn as points
const NEAR = 4.0; // an agent this many cells from a food cell, or closer, counts as near it
const TOP_TENTH = 'trail in the strongest tenth of cells'; // the chart's series
const NEAR_FOOD = 'agents near food';

/** The agents and the trail they share, in a square dish of `size` by `size` cells. */
class Colony {
  size: number;
  reach: number; // how far ahead the sensors are, in cells
  spread: number; // how many headings the side sensors are from straight ahead
  turn: number; // how many headings an agent turns at a time
  deposit: number;
  decay: number;
  sensing: boolean;
  prng: Prng;
  dx: number[] = [];
  dy: number[] = [];
  x: number[] = [];
  y: number[] = [];
  heading: number[] = [];
  trail: number[][]; // trail[row][column]; row 0 is the bottom of the dish

  constructor(
    size: number,
    agents: number,
    reach: number,
    spread: number,
    turn: number,
    deposit: number,
    decay: number,
    sensing: boolean,
    prng: Prng,
  ) {
    this.size = size;
    this.reach = reach;
    this.spread = spread;
    this.turn = turn;
    this.deposit = deposit;
    this.decay = decay;
    this.sensing = sensing;
    this.prng = prng;
    for (let h = 0; h < HEADINGS; h++) {
      this.dx.push(fmath.cos((TAU * h) / HEADINGS));
    }
    for (let h = 0; h < HEADINGS; h++) {
      this.dy.push(fmath.sin((TAU * h) / HEADINGS));
    }
    for (let k = 0; k < agents; k++) {
      const x = prng.nextDouble() * size;
      const y = prng.nextDouble() * size;
      this.x.push(x);
      this.y.push(y);
      this.heading.push(prng.nextInt(HEADINGS));
    }
    this.trail = Array.from({ length: size }, () => new Array<number>(size).fill(0.0));
  }

  inside(x: number, y: number): boolean {
    return 0.0 <= x && x < this.size && 0.0 <= y && y < this.size;
  }

  /** The trail under agent i's sensor in the given direction; -1 where the sensor is over the edge. */
  sensed(i: number, heading: number): number {
    const x = this.x[i] + this.reach * this.dx[heading];
    const y = this.y[i] + this.reach * this.dy[heading];
    if (!this.inside(x, y)) {
      return -1.0;
    }
    return this.trail[Math.trunc(y)][Math.trunc(x)];
  }

  /** The heading agent i takes this step. */
  steer(i: number): number {
    const heading = this.heading[i];
    const left = (heading + this.turn) % HEADINGS;
    const right = (heading + HEADINGS - this.turn) % HEADINGS;
    if (!this.sensing) {
      // a blind agent wanders: straight on, left or right at random
      const choice = this.prng.nextInt(3);
      return choice === 0 ? heading : choice === 1 ? left : right;
    }
    const ahead = this.sensed(i, heading);
    const toLeft = this.sensed(i, (heading + this.spread) % HEADINGS);
    const toRight = this.sensed(i, (heading + HEADINGS - this.spread) % HEADINGS);
    if (ahead > toLeft && ahead > toRight) {
      return heading;
    }
    if (ahead < toLeft && ahead < toRight) {
      // stronger on both sides: pick one at random
      return this.prng.nextInt(2) === 0 ? left : right;
    }
    if (toLeft > toRight) {
      return left;
    }
    if (toRight > toLeft) {
      return right;
    }
    return heading;
  }

  /** Every agent senses, turns, moves and deposits, in order; then food adds trail, and the trail spreads and fades. */
  step(food: [number, number][], foodAmount: number): void {
    for (let i = 0; i < this.x.length; i++) {
      const heading = this.steer(i);
      const x = this.x[i] + this.dx[heading];
      const y = this.y[i] + this.dy[heading];
      if (!this.inside(x, y)) {
        // at the wall: stay put and face a random way
        this.heading[i] = this.prng.nextInt(HEADINGS);
        continue;
      }
      this.heading[i] = heading;
      this.x[i] = x;
      this.y[i] = y;
      this.trail[Math.trunc(y)][Math.trunc(x)] += this.deposit;
    }
    for (const [column, row] of food) {
      this.trail[row][column] += foodAmount;
    }
    this.trail = this.blurred();
  }

  /** Each cell becomes the average of the nine cells around it (cells beyond the edge count as empty),
   * times the decay factor. */
  blurred(): number[][] {
    const n = this.size;
    const result = Array.from({ length: n }, () => new Array<number>(n).fill(0.0));
    for (let r = 0; r < n; r++) {
      for (let c = 0; c < n; c++) {
        let total = 0.0;
        for (let rr = r - 1; rr < r + 2; rr++) {
          for (let cc = c - 1; cc < c + 2; cc++) {
            if (0 <= rr && rr < n && 0 <= cc && cc < n) {
              total += this.trail[rr][cc];
            }
          }
        }
        result[r][c] = (this.decay * total) / 9.0;
      }
    }
    return result;
  }

  /** The percentage of all the trail that lies in the strongest tenth of the cells. */
  concentration(): number {
    const values = this.trail.flat().sort((a, b) => a - b);
    let total = 0.0;
    for (const value of values) {
      total += value;
    }
    if (total <= 0.0) {
      return 0.0;
    }
    let top = 0.0;
    for (let k = 0; k < Math.floor(values.length / 10); k++) {
      top += values[values.length - 1 - k];
    }
    return (100.0 * top) / total;
  }
}

/** The percentage of the agents that are within `NEAR` cells of the centre of a food cell. */
function nearFood(colony: Colony, food: [number, number][]): number {
  let count = 0;
  for (let i = 0; i < colony.x.length; i++) {
    let close = false;
    for (const [column, row] of food) {
      const dx = colony.x[i] - (column + 0.5);
      const dy = colony.y[i] - (row + 0.5);
      if (dx * dx + dy * dy <= NEAR * NEAR) {
        close = true;
      }
    }
    if (close) {
      count++;
    }
  }
  return (100.0 * count) / colony.x.length;
}

/** Colour the plane by the trail, clipped at `bright` so that food does not outshine the paths. */
function show(
  colony: Colony,
  plane: TracedPlane,
  chart: TracedPlot,
  points: number[],
  food: [number, number][],
  bright: number,
  steps: number,
  t: Tracer,
): void {
  t.set('step', steps);

  const shade = (x: number, y: number): number => {
    let value = colony.trail[Math.trunc(y)][Math.trunc(x)];
    if (value > bright) {
      value = bright;
    }
    return Math.trunc(value * 1000.0 + 0.5) / 1000.0;
  };

  plane.setField(colony.size, colony.size, shade);
  for (let k = 0; k < points.length; k++) {
    plane.move(points[k], Math.trunc(colony.x[k]), Math.trunc(colony.y[k]));
  }
  chart.add(TOP_TENTH, steps, colony.concentration());
  if (food.length > 0) {
    chart.add(NEAR_FOOD, steps, nearFood(colony, food));
  }
}

interface Input {
  size: number;
  agents: number;
  reach: number;
  spread: number;
  turn: number;
  deposit: number;
  decay: number;
  sensing: boolean;
  food: [number, number][];
  food_amount: number;
  steps: number;
  show_every: number;
  bright: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const size = input.size;
  const colony = new Colony(
    size,
    input.agents,
    input.reach,
    input.spread,
    input.turn,
    input.deposit,
    input.decay,
    input.sensing,
    new Prng(input.seed),
  );
  const plane = t.plane('dish', { x_min: 0, x_max: size - 1, y_min: 0, y_max: size - 1 });
  const food = input.food;
  const chart = t.plot('gathering', food.length > 0 ? [TOP_TENTH, NEAR_FOOD] : [TOP_TENTH], 'step', 'percent');
  t.set('agents', input.agents);
  for (const [column, row] of food) {
    plane.add(column, row, 'food', 'diamond');
  }
  const points: number[] = [];
  for (let k = 0; k < Math.min(TRACKED, input.agents); k++) {
    points.push(plane.add(Math.trunc(colony.x[k]), Math.trunc(colony.y[k])));
  }
  show(colony, plane, chart, points, food, input.bright, 0, t);
  for (let steps = 1; steps <= input.steps; steps++) {
    colony.step(food, input.food_amount);
    if (steps % input.show_every === 0 || steps === input.steps) {
      show(colony, plane, chart, points, food, input.bright, steps, t);
    }
  }
}
