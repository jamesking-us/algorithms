// Contrastive learning: pull the two views of each item together and push every other item away.
//
// Every view has an embedding, a point on the unit circle, and the similarity of two views is the dot
// product of their embeddings. For each view the loss is a softmax over all the other views, at a
// temperature, that wants the partner view to win (InfoNCE). Gradient descent moves the points along the
// circle. Here each embedding is its own free parameter; a real system trains a network that produces them.
import { Prng, fmath, type PlaneSpec, type Tracer } from '#algoviz';

/** Newton's method for the square root, written out so every language rounds the same way. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let guess = x > 1.0 ? x : 1.0;
  for (let i = 0; i < 60; i++) {
    guess = 0.5 * (guess + x / guess);
  }
  return guess;
}

/** The unit vector in the direction of v. */
function ontoCircle(v: number[]): number[] {
  const length = squareRoot(v[0] * v[0] + v[1] * v[1]);
  return [v[0] / length, v[1] / length];
}

/** The dot product of two unit vectors: the cosine of the angle between them. */
function similarity(a: number[], b: number[]): number {
  return a[0] * b[0] + a[1] * b[1];
}

/** Views 2k and 2k+1 are the two views of item k. */
function partner(view: number): number {
  return view % 2 === 0 ? view + 1 : view - 1;
}

/** The softmax over every view but i itself of similarity / temperature: how hard i looks at each. */
function attention(u: number[][], i: number, temperature: number): number[] {
  const scores = u.map((_, k) => similarity(u[i], u[k]) / temperature);
  let top = scores[partner(i)];
  for (let k = 0; k < u.length; k++) {
    if (k !== i && scores[k] > top) {
      top = scores[k];
    }
  }
  const weights = u.map((_, k) => (k === i ? 0.0 : fmath.exp(scores[k] - top)));
  let total = 0.0;
  for (let k = 0; k < u.length; k++) {
    total += weights[k];
  }
  return weights.map((w) => w / total);
}

/** The mean over views of -log(share of the softmax the partner gets); without the push, just -similarity / T. */
function loss(u: number[][], temperature: number, push: boolean): number {
  let total = 0.0;
  for (let i = 0; i < u.length; i++) {
    if (push) {
      total -= fmath.log(attention(u, i, temperature)[partner(i)]);
    } else {
      total -= similarity(u[i], u[partner(i)]) / temperature;
    }
  }
  return total / u.length;
}

/** The slope of the loss with respect to each embedding.
 *
 * The loss of view i changes with the similarity s(i, k) at the rate (p(i, k) - [k is i's partner]) / T:
 * negative for the partner (raise that similarity), positive for everyone else (lower it). */
function slopes(u: number[][], temperature: number, push: boolean): number[][] {
  const n = u.length;
  const result: number[][] = [];
  for (let i = 0; i < n; i++) {
    result.push([0.0, 0.0]);
  }
  for (let i = 0; i < n; i++) {
    const p = push ? attention(u, i, temperature) : new Array<number>(n).fill(0.0);
    for (let k = 0; k < n; k++) {
      if (k === i) {
        continue;
      }
      const rate = (p[k] - (k === partner(i) ? 1.0 : 0.0)) / (temperature * n);
      // s(i, k) = u[i] · u[k] depends on both ends.
      result[i][0] += rate * u[k][0];
      result[i][1] += rate * u[k][1];
      result[k][0] += rate * u[i][0];
      result[k][1] += rate * u[i][1];
    }
  }
  return result;
}

/** One step of gradient descent, then every embedding is put back on the circle. */
function step(u: number[][], temperature: number, push: boolean, rate: number): void {
  const g = slopes(u, temperature, push);
  for (let i = 0; i < u.length; i++) {
    u[i] = ontoCircle([u[i][0] - rate * g[i][0], u[i][1] - rate * g[i][1]]);
  }
}

/** The mean similarity of a view and its partner: 1 when every pair has met. */
function ownPair(u: number[][]): number {
  let total = 0.0;
  for (let i = 0; i < u.length; i++) {
    total += similarity(u[i], u[partner(i)]);
  }
  return total / u.length;
}

/** The mean, over views, of the similarity to the closest view of a different item. */
function nearestOther(u: number[][]): number {
  let total = 0.0;
  for (let i = 0; i < u.length; i++) {
    let best = -1.0;
    for (let k = 0; k < u.length; k++) {
      if (k !== i && k !== partner(i)) {
        best = Math.max(best, similarity(u[i], u[k]));
      }
    }
    total += best;
  }
  return total / u.length;
}

/** Points around the unit circle, for the picture only. */
function circle(segments: number): [number, number][] {
  const points: [number, number][] = [];
  for (let k = 0; k < segments; k++) {
    const angle = (2.0 * fmath.PI * k) / segments;
    points.push([fmath.cos(angle), fmath.sin(angle)]);
  }
  return points;
}

interface Input {
  items: string[];
  temperature: number;
  push: boolean;
  seed: number;
  start_spread: number;
  plane: PlaneSpec;
  epochs: number;
  every: number;
  rate: number;
}

export function run(input: Input, t: Tracer): void {
  const names = input.items;
  const temperature = input.temperature;
  const push = input.push;
  const prng = new Prng(input.seed);
  // An untrained start: every embedding is the same direction plus a little noise.
  const u: number[][] = [];
  for (let i = 0; i < 2 * names.length; i++) {
    const dx = prng.nextGaussian() * input.start_spread;
    const dy = prng.nextGaussian() * input.start_spread;
    u.push(ontoCircle([1.0 + dx, dy]));
  }

  const plane = t.plane('embeddings', input.plane);
  plane.path('unit circle', circle(48), true);
  const points: number[] = [];
  for (let i = 0; i < u.length; i++) {
    const point = plane.add(u[i][0], u[i][1], names[Math.floor(i / 2)] + String((i % 2) + 1));
    plane.group(point, Math.floor(i / 2));
    points.push(point);
  }
  const chart = t.plot('similarity', ['own pair', 'nearest other item'], 'epoch', 'similarity');
  const lossChart = t.plot('loss', ['loss'], 'epoch', 'loss');
  t.set('temperature', temperature);
  t.set('epoch', 0);
  chart.add('own pair', 0, ownPair(u));
  chart.add('nearest other item', 0, nearestOther(u));
  lossChart.add('loss', 0, loss(u, temperature, push));
  if (!push) {
    t.note('The push-apart term is switched off: only the pull between the two views of an item is left');
  }

  const epochs = input.epochs;
  const every = input.every;
  for (let epoch = 1; epoch <= epochs; epoch++) {
    step(u, temperature, push, input.rate);
    if (epoch % every === 0 || epoch === epochs) {
      t.set('epoch', epoch);
      for (let i = 0; i < u.length; i++) {
        plane.move(points[i], u[i][0], u[i][1]);
      }
      chart.add('own pair', epoch, ownPair(u));
      chart.add('nearest other item', epoch, nearestOther(u));
      lossChart.add('loss', epoch, loss(u, temperature, push));
    }
  }

  const pair = ownPair(u);
  const other = nearestOther(u);
  t.set('own pair', pair);
  t.set('nearest other item', other);
  // With the items spread evenly round the circle, neighbours would be this similar and no more.
  const even = fmath.cos((2.0 * fmath.PI) / names.length);
  if (other > 0.9) {
    t.note('Other items are as close as the partner: the embedding cannot tell items apart');
  } else if (pair > 0.9 && other > even + 0.15) {
    t.note('Each pair has met, but the items are still crowded together, not spread evenly round the circle: the push apart has been weak');
  } else if (pair > 0.9) {
    t.note('Each pair has met and the items stand apart: similarity now means same item');
  } else {
    t.note('The pairs have not met yet');
  }
}
