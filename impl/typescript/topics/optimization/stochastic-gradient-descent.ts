// Stochastic gradient descent: fit a line by stepping on the slope of a few random points at a time, beside full-batch descent.
import { Prng, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** The average squared vertical distance from the points to the line y = w·x + b, over all the data. */
function meanSquaredError(xs: number[], ys: number[], w: number, b: number): number {
  let total = 0.0;
  for (let i = 0; i < xs.length; i++) {
    const residual = (w * xs[i] + b) - ys[i];
    total += residual * residual;
  }
  return total / xs.length;
}

/** The slope of the mean squared error over the points in `batch` only: an estimate of the full slope. */
function gradient(xs: number[], ys: number[], batch: number[], w: number, b: number): [number, number] {
  let sumW = 0.0;
  let sumB = 0.0;
  for (const i of batch) {
    const residual = (w * xs[i] + b) - ys[i];
    sumW += residual * xs[i];
    sumB += residual;
  }
  return [2.0 * sumW / batch.length, 2.0 * sumB / batch.length];
}

/** The two ends of y = w·x + b at the left and right edges of the plane. */
function line(plane: TracedPlane, w: number, b: number): [number, number][] {
  return [[plane.xMin(), w * plane.xMin() + b], [plane.xMax(), w * plane.xMax() + b]];
}

/** Train both fits for `epochs` passes over the data. Return the minibatch w, b and the full-batch w, b. */
export function train(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, xs: number[], ys: number[], rate: number, decay: number,
  batchSize: number, epochs: number, prng: Prng,
): [number, number, number, number] {
  const n = xs.length;
  const every = [...xs.keys()];
  let w = 0.0; // the minibatch fit
  let b = 0.0;
  let fullW = 0.0; // the full-batch fit
  let fullB = 0.0;
  plane.path('minibatch fit', line(plane, w, b), false, 'tree');
  plane.path('full-batch fit', line(plane, fullW, fullB), false, 'active');
  const startError = meanSquaredError(xs, ys, w, b);
  chart.add('minibatch', 0, startError);
  chart.add('full batch', 0, startError);
  let updates = 0;

  for (let epoch = 0; epoch < epochs; epoch++) {
    t.set('epoch', epoch + 1);
    const step = rate / (1.0 + decay * epoch); // the learning rate, shrinking from one epoch to the next if decay > 0
    t.set('rate', step);
    // A fresh random order each epoch; consecutive slices of it are the batches.
    const order = [...xs.keys()];
    prng.shuffle(order);
    for (let first = 0; first < n; first += batchSize) {
      const batch = order.slice(first, first + batchSize);
      plane.markAll(batch, 'frontier');
      const [slopeW, slopeB] = gradient(xs, ys, batch, w, b);
      w -= step * slopeW;
      b -= step * slopeB;
      updates += 1;
      plane.path('minibatch fit', line(plane, w, b), false, 'tree');
      chart.add('minibatch', epoch + (first + batch.length) / n, meanSquaredError(xs, ys, w, b));
      plane.markAll(batch, 'idle');
    }
    t.set('minibatch updates', updates);

    // Full-batch descent takes one step per pass, on the exact slope.
    const [slopeW, slopeB] = gradient(xs, ys, every, fullW, fullB);
    fullW -= step * slopeW;
    fullB -= step * slopeB;
    plane.path('full-batch fit', line(plane, fullW, fullB), false, 'active');
    chart.add('full batch', epoch + 1, meanSquaredError(xs, ys, fullW, fullB));
  }

  t.set('w', w);
  t.set('b', b);
  return [w, b, fullW, fullB];
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  rate: number;
  decay: number;
  batch_size: number;
  epochs: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const xs = input.points.map(([x]) => x);
  const ys = input.points.map(([, y]) => y);
  for (let i = 0; i < xs.length; i++) {
    plane.add(xs[i], ys[i]);
  }
  t.legend('frontier', 'In this batch');
  t.legend('tree', 'Minibatch fit');
  t.legend('active', 'Full-batch fit');
  const chart = t.plot('error', ['minibatch', 'full batch'], 'epoch', 'mean squared error');
  train(plane, chart, t, xs, ys, input.rate, input.decay, input.batch_size, input.epochs,
    new Prng(input.seed));
}
