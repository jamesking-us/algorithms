// Active learning: let the model choose which points to have labelled, one at a time.
//
// A pool of points starts unlabelled except for one point of each class. Each round a logistic regression is fitted
// to the labelled points and asks for one more label. Uncertainty sampling asks for the unlabelled point the model is
// least sure about: the one nearest its boundary. Random sampling, run alongside on the same pool, asks for any
// unlabelled point. Labels come from the pool's hidden classes: the stand-in for a person answering.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

interface Cluster {
  count: number;
  x: number;
  y: number;
  spread: number;
  label: number;
}

/** Points scattered around each cluster's centre, each with its cluster's class. */
function makePool(prng: Prng, clusters: Cluster[]): [number[], number[], number[]] {
  const xs: number[] = [];
  const ys: number[] = [];
  const labels: number[] = [];
  for (const cluster of clusters) {
    for (let k = 0; k < cluster.count; k++) {
      const dx = prng.nextGaussian();
      const dy = prng.nextGaussian();
      xs.push(cluster.x + cluster.spread * dx);
      ys.push(cluster.y + cluster.spread * dy);
      labels.push(cluster.label);
    }
  }
  return [xs, ys, labels];
}

/** Logistic regression by gradient descent from zero: [bias, weight on x, weight on y]. A small penalty on the
 * two weights keeps them finite when the labelled points can be split perfectly. */
function fit(xs: number[], ys: number[], labels: number[], chosen: number[], steps: number, rate: number, penalty: number): number[] {
  const w = [0.0, 0.0, 0.0];
  for (let step = 0; step < steps; step++) {
    const slope = [0.0, 0.0, 0.0];
    for (const k of chosen) {
      const error = fmath.sigmoid(w[0] + w[1] * xs[k] + w[2] * ys[k]) - labels[k];
      slope[0] += error;
      slope[1] += error * xs[k];
      slope[2] += error * ys[k];
    }
    w[0] -= (rate * slope[0]) / chosen.length;
    w[1] -= rate * (slope[1] / chosen.length + penalty * w[1]);
    w[2] -= rate * (slope[2] / chosen.length + penalty * w[2]);
  }
  return w;
}

/** The percentage of the whole pool the model classifies correctly. */
function accuracy(w: number[], xs: number[], ys: number[], labels: number[]): number {
  let right = 0;
  for (let k = 0; k < xs.length; k++) {
    if ((w[0] + w[1] * xs[k] + w[2] * ys[k] >= 0.0) === (labels[k] === 1)) {
      right += 1;
    }
  }
  return Math.floor((100 * right) / xs.length);
}

/** Where the line bias + a·x + b·y = 0 crosses the edges of the plane: the first two crossings found. */
function boundary(w: number[], plane: TracedPlane): [number, number][] {
  const ends: [number, number][] = [];
  if (w[2] !== 0.0) {
    for (const x of [plane.xMin(), plane.xMax()]) {
      const y = -(w[0] + w[1] * x) / w[2];
      if (plane.yMin() <= y && y <= plane.yMax()) {
        ends.push([x, y]);
      }
    }
  }
  if (w[1] !== 0.0) {
    for (const y of [plane.yMin(), plane.yMax()]) {
      const x = -(w[0] + w[2] * y) / w[1];
      if (plane.xMin() < x && x < plane.xMax()) {
        ends.push([x, y]);
      }
    }
  }
  return ends.slice(0, 2);
}

/** The unlabelled point closest to the boundary: the smallest |bias + a·x + b·y| (the first on a tie). */
function mostUncertain(w: number[], xs: number[], ys: number[], labelled: boolean[]): number {
  let best = -1;
  let bestMargin = 0.0;
  for (let k = 0; k < xs.length; k++) {
    if (labelled[k]) {
      continue;
    }
    let margin = w[0] + w[1] * xs[k] + w[2] * ys[k];
    margin = margin >= 0.0 ? margin : -margin;
    if (best < 0 || margin < bestMargin) {
      best = k;
      bestMargin = margin;
    }
  }
  return best;
}

/** An unlabelled point chosen at random. */
function anyUnlabelled(prng: Prng, labelled: boolean[]): number {
  const left: number[] = [];
  for (let k = 0; k < labelled.length; k++) {
    if (!labelled[k]) {
      left.push(k);
    }
  }
  return left[prng.nextInt(left.length)];
}

interface Input {
  seed: number;
  clusters: Cluster[];
  steps: number;
  rate: number;
  penalty: number;
  plane: PlaneSpec;
  queries: number;
}

export function run(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const [xs, ys, labels] = makePool(prng, input.clusters);
  const steps = input.steps;
  const rate = input.rate;
  const penalty = input.penalty;
  t.legend('done', 'Asked by uncertainty sampling');
  t.legend('frontier', 'Asked by random sampling');

  const plane = t.plane('pool', input.plane);
  for (let k = 0; k < xs.length; k++) {
    plane.add(xs[k], ys[k]);
  }
  const chart = t.plot('accuracy on the pool', ['uncertainty', 'random'], 'labels', 'accuracy %', { yRange: [0, 100] });
  const everything = fit(
    xs,
    ys,
    labels,
    xs.map((_, k) => k),
    steps,
    rate,
    penalty,
  );
  chart.reference('every label', accuracy(everything, xs, ys, labels));

  // Both strategies start from the same two labels: the first point of each class.
  const best = accuracy(everything, xs, ys, labels);
  const first = [labels.indexOf(0), labels.indexOf(1)];
  const asked = [[...first], [...first]];
  const labelled = [new Array<boolean>(xs.length).fill(false), new Array<boolean>(xs.length).fill(false)];
  for (const k of first) {
    labelled[0][k] = true;
    labelled[1][k] = true;
    plane.group(k, labels[k]);
    plane.mark(k, 'done');
  }
  const names = ['uncertainty', 'random'];
  const reached = [0, 0]; // how many labels each strategy needed to come within 2 points of the every-label model
  t.note('One labelled point of each class to start. Each round both strategies fit a logistic regression and ask for one more label');
  for (let roundNumber = 0; roundNumber <= input.queries; roundNumber++) {
    for (let s = 0; s < 2; s++) {
      const w = fit(xs, ys, labels, asked[s], steps, rate, penalty);
      plane.path(`${names[s]} boundary`, boundary(w, plane), false, s === 0 ? 'path' : 'frontier');
      const score = accuracy(w, xs, ys, labels);
      chart.add(names[s], asked[s].length, score);
      if (reached[s] === 0 && score >= best - 2) {
        reached[s] = asked[s].length;
      }
      if (roundNumber === input.queries) {
        continue;
      }
      const k = s === 0 ? mostUncertain(w, xs, ys, labelled[s]) : anyUnlabelled(prng, labelled[s]);
      labelled[s][k] = true;
      asked[s].push(k);
      plane.group(k, labels[k]);
      if (s === 0 || !labelled[0][k]) {
        plane.mark(k, s === 0 ? 'done' : 'frontier');
      }
    }
    t.set('labels', asked[0].length);
  }

  if (reached[0] > 0 && reached[1] > 0) {
    t.note(`Within 2 points of the model given every label (${best}%): uncertainty sampling after ${reached[0]} labels, random sampling after ${reached[1]}`);
  } else if (reached[1] > 0) {
    t.note(`Random sampling comes within 2 points of the model given every label (${best}%) after ${reached[1]} labels; uncertainty sampling never does. Asking only near its own boundary, it never learns what it does not know`);
  } else if (reached[0] > 0) {
    t.note(`Uncertainty sampling comes within 2 points of the model given every label (${best}%) after ${reached[0]} labels; random sampling never does`);
  } else {
    t.note(`Neither strategy comes within 2 points of the model given every label (${best}%) in ${asked[0].length} labels`);
  }
}
