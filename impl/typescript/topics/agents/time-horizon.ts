// Time horizon: every task has a length (how long it takes a skilled person, in minutes) and an outcome
// (the system passed or failed). Fit a logistic curve of success against the logarithm of the length by
// gradient descent, and read off the length at which the curve crosses 50 percent: the system's 50% time
// horizon.
import { fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const LN2 = 0.6931471805599453;
const EPOCHS = 300;
const RATE = 0.5;
const STATE = ['target', 'frontier']; // how the first and the second system's curves are drawn

/** The length on a log scale: log2 of the minutes, so one unit is a doubling. */
function doublings(minutes: number): number {
  return fmath.log(minutes) / LN2;
}

/** The average of -log(probability the curve gave to what happened). */
function logLoss(xs: number[], passed: number[], centre: number, bias: number, slope: number): number {
  let total = 0.0;
  for (let i = 0; i < xs.length; i++) {
    const z = bias + slope * (xs[i] - centre);
    const margin = passed[i] === 1 ? z : -z;
    total += fmath.log(1.0 + fmath.exp(-margin));
  }
  return total / xs.length;
}

/** The fitted probability of success, sampled across the plane. */
function curve(plane: TracedPlane, centre: number, bias: number, slope: number): [number, number][] {
  const points: [number, number][] = [];
  for (let k = 0; k < 33; k++) {
    const x = plane.xMin() + ((plane.xMax() - plane.xMin()) * k) / 32;
    points.push([x, fmath.sigmoid(bias + slope * (x - centre))]);
  }
  return points;
}

/** Gradient descent on the log loss of p(pass) = sigmoid(bias + slope * (x - centre)), where x is the
 * log length and centre is the mean of the xs. Return centre, bias and slope. */
function fit(
  name: string,
  state: string,
  xs: number[],
  passed: number[],
  plane: TracedPlane,
  chart: TracedPlot,
): [number, number, number] {
  const n = xs.length;
  let centre = 0.0;
  for (const x of xs) {
    centre += x;
  }
  centre /= n;
  let bias = 0.0;
  let slope = 0.0;
  chart.add(name, 0, logLoss(xs, passed, centre, bias, slope));
  for (let epoch = 1; epoch <= EPOCHS; epoch++) {
    let gradBias = 0.0;
    let gradSlope = 0.0;
    for (let i = 0; i < n; i++) {
      const error = fmath.sigmoid(bias + slope * (xs[i] - centre)) - passed[i];
      gradBias += error;
      gradSlope += error * (xs[i] - centre);
    }
    bias -= (RATE * gradBias) / n;
    slope -= (RATE * gradSlope) / n;
    if (epoch <= 10 || epoch % 10 === 0) {
      // every early step, then every tenth
      plane.path(name, curve(plane, centre, bias, slope), false, state);
      chart.add(name, epoch, logLoss(xs, passed, centre, bias, slope));
    }
  }
  return [centre, bias, slope];
}

/** The log length at which the fitted curve crosses one half, or null if success does not fall with
 * length. */
function horizon(centre: number, bias: number, slope: number): number | null {
  if (slope >= 0.0) {
    return null;
  }
  return centre - bias / slope;
}

interface System {
  name: string;
  tasks: [number, number][];
}

interface Input {
  plane: PlaneSpec;
  systems: System[];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('tasks', input.plane);
  plane.path('50%', [
    [plane.xMin(), 0.5],
    [plane.xMax(), 0.5],
  ]);
  const systems = input.systems;
  const chart = t.plot(
    'log loss',
    systems.map((system) => system.name),
    'epoch',
    'log loss',
  );
  for (let s = 0; s < systems.length; s++) {
    const system = systems[s];
    const name = system.name;
    t.legend(STATE[s], name);
    const xs: number[] = [];
    const passed: number[] = [];
    for (const [length, outcome] of system.tasks) {
      const x = doublings(length);
      // Passes sit along the top and fails along the bottom; the second system a little inside.
      const point = plane.add(x, outcome === 1 ? 1.0 - 0.06 * s : 0.06 * s);
      plane.mark(point, STATE[s]);
      xs.push(x);
      passed.push(outcome);
    }
    const [centre, bias, slope] = fit(name, STATE[s], xs, passed, plane, chart);
    const crossing = horizon(centre, bias, slope);
    const shortest = Math.min(...xs);
    const longest = Math.max(...xs);
    if (crossing === null || crossing > longest + 6.0 || crossing < shortest - 6.0) {
      t.note(`${name}: the fitted curve does not cross 50% anywhere near these task lengths, so they give no horizon`);
      continue;
    }
    const minutes = Math.trunc(fmath.exp(crossing * LN2) + 0.5);
    if (plane.xMin() <= crossing && crossing <= plane.xMax()) {
      const marker = plane.add(crossing, 0.5, `${name}: ${minutes} min`, 'diamond');
      plane.mark(marker, STATE[s]);
    }
    t.set(`horizon of ${name} (minutes)`, minutes);
    if (crossing > longest) {
      t.note(
        `${name}: the curve crosses 50% at about ${minutes} minutes, beyond the longest task tried. ` +
          'That is an extrapolation: the suite needs longer tasks to pin it down',
      );
    } else if (crossing < shortest) {
      t.note(
        `${name}: the curve crosses 50% at about ${minutes} minutes, below the shortest task tried. ` +
          'That is an extrapolation: the suite needs shorter tasks to pin it down',
      );
    } else {
      t.note(`${name}: the curve crosses 50% at about ${minutes} minutes, its 50% time horizon`);
    }
  }
}
