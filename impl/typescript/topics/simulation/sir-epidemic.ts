// The SIR epidemic model, twice: people on a grid who meet four others a day, and the differential equations.
//
// Everyone is susceptible (S), infected (I) or recovered (R). On the grid, each day every infected person meets four
// people, either the neighbours above, right, below and left or four people picked at random from the whole grid,
// infects each one who is susceptible with probability beta, and then recovers with probability gamma; all changes
// are worked out from the day before. The basic reproduction number R0 is the number of people one case infects in
// a population with no immunity: here R0 = 4 * beta / gamma, so beta = R0 * gamma / 4. The equations describe a
// well-mixed population with the same R0, as fractions of it:
// S' = -b * S * I, I' = b * S * I - gamma * I, R' = gamma * I, with b = R0 * gamma. They are integrated with RK4.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const SUSCEPTIBLE = 0;
const INFECTED = 1;
const RECOVERED = 2;
const STEPS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1]]; // above, right, below, left
const SUBSTEPS = 4; // RK4 steps per day

/** The people (r, c) meets today: its neighbours on the grid, or four people anywhere. */
function contacts(n: number, r: number, c: number, mixing: string, prng: Prng): [number, number][] {
  const met: [number, number][] = [];
  if (mixing === 'neighbours') {
    for (const [dr, dc] of STEPS) {
      if (0 <= r + dr && r + dr < n && 0 <= c + dc && c + dc < n) {
        met.push([r + dr, c + dc]);
      }
    }
    return met;
  }
  for (let k = 0; k < 4; k++) {
    const cell = prng.nextInt(n * n);
    met.push([Math.floor(cell / n), cell % n]);
  }
  return met;
}

/** One day on the grid. `people` is the day before and is only read; returns the new day. Infected people act
 * in reading order: each meets its contacts and infects them, then may recover. */
function spread(grid: TracedGrid, people: number[][], mixing: string, beta: number, gamma: number, prng: Prng): number[][] {
  const n = people.length;
  const after = people.map((row) => [...row]);
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      if (people[r][c] !== INFECTED) {
        continue;
      }
      for (const [mr, mc] of contacts(n, r, c, mixing, prng)) {
        if (after[mr][mc] === SUSCEPTIBLE && prng.nextDouble() < beta) {
          after[mr][mc] = INFECTED;
          grid.mark(mr, mc, 'path');
        }
      }
      if (prng.nextDouble() < gamma) {
        after[r][c] = RECOVERED;
        grid.mark(r, c, 'done');
      }
    }
  }
  return after;
}

/** (S', I', R') for the well-mixed model. */
function derivative(s: number, i: number, b: number, gamma: number): [number, number, number] {
  const infections = b * s * i;
  const recoveries = gamma * i;
  return [-infections, infections - recoveries, recoveries];
}

/** One RK4 step of size h. */
function rk4(s: number, i: number, r: number, b: number, gamma: number, h: number): [number, number, number] {
  const [ds1, di1, dr1] = derivative(s, i, b, gamma);
  const [ds2, di2, dr2] = derivative(s + (h / 2.0) * ds1, i + (h / 2.0) * di1, b, gamma);
  const [ds3, di3, dr3] = derivative(s + (h / 2.0) * ds2, i + (h / 2.0) * di2, b, gamma);
  const [ds4, di4, dr4] = derivative(s + h * ds3, i + h * di3, b, gamma);
  return [
    s + (h / 6.0) * (ds1 + 2.0 * ds2 + 2.0 * ds3 + ds4),
    i + (h / 6.0) * (di1 + 2.0 * di2 + 2.0 * di3 + di4),
    r + (h / 6.0) * (dr1 + 2.0 * dr2 + 2.0 * dr3 + dr4),
  ];
}

function count(people: number[][], state: number): number {
  let total = 0;
  for (const row of people) {
    for (const cell of row) {
      if (cell === state) {
        total++;
      }
    }
  }
  return total;
}

/** Add one day to the chart: the grid's fractions, then the equations'. */
function plotDay(chart: TracedPlot, day: number, people: number[][], s: number, i: number, r: number): void {
  const total = people.length * people.length;
  chart.add('S grid', day, count(people, SUSCEPTIBLE) / total);
  chart.add('I grid', day, count(people, INFECTED) / total);
  chart.add('R grid', day, count(people, RECOVERED) / total);
  chart.add('S model', day, s);
  chart.add('I model', day, i);
  chart.add('R model', day, r);
}

/** Run both models for `days` days, from the same starting fractions. The grid stops when nobody is infected. */
function epidemic(
  grid: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  people: number[][],
  mixing: string,
  r0: number,
  gamma: number,
  days: number,
  prng: Prng,
): number[][] {
  const beta = (r0 * gamma) / 4.0;
  const b = r0 * gamma;
  const total = people.length * people.length;
  let s = count(people, SUSCEPTIBLE) / total;
  let i = count(people, INFECTED) / total;
  let r = count(people, RECOVERED) / total;
  plotDay(chart, 0, people, s, i, r);
  for (let day = 1; day <= days; day++) {
    people = spread(grid, people, mixing, beta, gamma, prng);
    for (let k = 0; k < SUBSTEPS; k++) {
      [s, i, r] = rk4(s, i, r, b, gamma, 1.0 / SUBSTEPS);
    }
    t.set('day', day);
    plotDay(chart, day, people, s, i, r);
    if (count(people, INFECTED) === 0) {
      t.note(`Nobody on the grid is infected any more: ${count(people, SUSCEPTIBLE)} of ${total} never caught it.`);
      break;
    }
  }
  return people;
}

interface Input {
  size: number;
  mixing: string;
  r0: number;
  gamma: number;
  vaccinated: number;
  infected: [number, number][];
  days: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Infected');
  t.legend('done', 'Recovered');
  t.legend('visited', 'Vaccinated');
  const n = input.size;
  const prng = new Prng(input.seed);
  const grid = t.grid('people', { cells: new Array<string>(n).fill('.'.repeat(n)) });
  const people = Array.from({ length: n }, () => new Array<number>(n).fill(SUSCEPTIBLE));
  for (let r = 0; r < n; r++) {
    for (let c = 0; c < n; c++) {
      if (prng.nextInt(100) < input.vaccinated) {
        people[r][c] = RECOVERED;
        grid.mark(r, c, 'visited');
      }
    }
  }
  for (const [r, c] of input.infected) {
    people[r][c] = INFECTED;
    grid.mark(r, c, 'path');
  }
  const chart = t.plot('epidemic', ['S grid', 'I grid', 'R grid', 'S model', 'I model', 'R model'], 'day', 'fraction of people');
  t.set('R0', input.r0);
  t.set('beta', (input.r0 * input.gamma) / 4.0);
  t.set('gamma', input.gamma);
  epidemic(grid, chart, t, people, input.mixing, input.r0, input.gamma, input.days, prng);
}
