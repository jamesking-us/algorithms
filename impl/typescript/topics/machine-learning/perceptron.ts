// Perceptron: learn a straight line that separates two classes by correcting one mistake at a time.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

/** Class 1 on the positive side of the line w1·x + w2·y + b = 0, class 0 otherwise. */
function predict(w1: number, w2: number, b: number, x: number, y: number): number {
  return w1 * x + w2 * y + b > 0.0 ? 1 : 0;
}

/** Two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane. None if there is no line. */
function boundary(plane: TracedPlane, w1: number, w2: number, b: number): [number, number][] {
  if (w1 === 0.0 && w2 === 0.0) {
    return [];
  }
  if (Math.abs(w2) >= Math.abs(w1)) {
    // closer to horizontal: one end on the left edge, one on the right
    return [
      [plane.xMin(), -(w1 * plane.xMin() + b) / w2],
      [plane.xMax(), -(w1 * plane.xMax() + b) / w2],
    ];
  }
  return [
    [-(w2 * plane.yMin() + b) / w1, plane.yMin()],
    [-(w2 * plane.yMax() + b) / w1, plane.yMax()],
  ];
}

/** Return the weights w1, w2, b and whether an epoch passed without a mistake. */
function perceptron(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  points: number[],
  labels: number[],
  maxEpochs: number,
): [number, number, number, boolean] {
  let w1 = 0.0;
  let w2 = 0.0;
  let b = 0.0;
  for (let epoch = 1; epoch <= maxEpochs; epoch++) {
    t.set('epoch', epoch);
    let mistakes = 0;
    for (let i = 0; i < points.length; i++) {
      plane.probe(points[i]);
      const x = plane.x(points[i]);
      const y = plane.y(points[i]);
      const error = labels[i] - predict(w1, w2, b, x, y);
      if (error !== 0) {
        // The update rule: add the point to the weights if it should be on the
        // positive side, subtract it if it should be on the other.
        mistakes += 1;
        plane.mark(points[i], 'active');
        w1 += error * x;
        w2 += error * y;
        b += error;
        plane.path('boundary', boundary(plane, w1, w2, b));
        plane.mark(points[i], 'idle');
      }
    }
    chart.add('mistakes', epoch, mistakes);
    if (mistakes === 0) {
      plane.path('boundary', boundary(plane, w1, w2, b), false, 'path');
      return [w1, w2, b, true];
    }
  }
  t.note(`Stopped at the limit of ${maxEpochs} epochs: the last one still made mistakes`);
  return [w1, w2, b, false];
}

interface Input {
  plane: PlaneSpec;
  points: [number, number, number][];
  max_epochs: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const points: number[] = [];
  const labels: number[] = [];
  for (const [x, y, label] of input.points) {
    const point = plane.add(x, y);
    plane.group(point, label);
    points.push(point);
    labels.push(label);
  }
  const chart = t.plot('mistakes', ['mistakes'], 'epoch', 'mistakes');
  perceptron(plane, chart, t, points, labels, input.max_epochs);
}
