// Knowledge distillation: a small student model learns from a teacher's whole probability table, not only from
// its top answer.
//
// The teacher is given: a table of scores, one per class, for every point. The student is softmax
// regression. It is trained twice from the same start: once on hard labels (the teacher's top class
// and nothing else) and once on the teacher's probabilities softened by a temperature.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

// The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
const COLOURS = ['tree', 'active', 'done'];
const LOSS = 0; // the columns of the results table
const WRONG = 1;

type Point = [number, number];

/** The softmax of scores / temperature. A temperature above 1 moves probability from the top class to the others. */
function soften(scores: number[], temperature: number): number[] {
  const top = Math.max(...scores);
  const p = scores.map((score) => fmath.exp((score - top) / temperature));
  let total = 0.0;
  for (const value of p) {
    total += value;
  }
  return p.map((value) => value / total);
}

/** The class with the highest score; the earliest of several equal. */
function topClass(scores: number[]): number {
  let best = 0;
  for (let k = 1; k < scores.length; k++) {
    if (scores[k] > scores[best]) {
      best = k;
    }
  }
  return best;
}

/** Each class's score w_x·x + w_y·y + b at a position. */
function studentScores(weights: number[][], x: number, y: number): number[] {
  return weights.map((w) => w[0] * x + w[1] * y + w[2]);
}

/** How far the student is from the teacher on these points: the average cross-entropy between
 * the teacher's probabilities and the student's, both at temperature 1. */
function distance(weights: number[][], points: Point[], teacher: number[][]): number {
  let total = 0.0;
  for (let i = 0; i < points.length; i++) {
    const z = studentScores(weights, points[i][0], points[i][1]);
    const top = Math.max(...z);
    let spread = 0.0;
    for (const score of z) {
      spread += fmath.exp(score - top);
    }
    const logSum = top + fmath.log(spread);
    const q = soften(teacher[i], 1.0);
    for (let k = 0; k < z.length; k++) {
      total += q[k] * (logSum - z[k]); // -q_k · log p_k, written so that it never asks for log(0)
    }
  }
  return total / points.length;
}

/** The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman). */
function clip(polygon: Point[], a: number, b: number, c: number): Point[] {
  const kept: Point[] = [];
  for (let k = 0; k < polygon.length; k++) {
    const [px, py] = polygon[k];
    const [qx, qy] = polygon[(k + 1) % polygon.length];
    const pSide = a * px + b * py + c;
    const qSide = a * qx + b * qy + c;
    if (pSide >= 0.0) {
      kept.push([px, py]);
    }
    if ((pSide >= 0.0) !== (qSide >= 0.0)) {
      const share = pSide / (pSide - qSide);
      kept.push([px + share * (qx - px), py + share * (qy - py)]);
    }
  }
  return kept;
}

/** Where class k scores at least as high as every other class: the plane cut by one line per rival. */
function region(plane: TracedPlane, weights: number[][], k: number): Point[] {
  let polygon: Point[] = [
    [plane.xMin(), plane.yMin()],
    [plane.xMax(), plane.yMin()],
    [plane.xMax(), plane.yMax()],
    [plane.xMin(), plane.yMax()],
  ];
  for (let j = 0; j < weights.length; j++) {
    if (j !== k && polygon.length > 0) {
      polygon = clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1], weights[k][2] - weights[j][2]);
    }
  }
  return polygon.length >= 3 ? polygon : [];
}

/** What a training run needs besides its targets: the data and the step sizes. */
class Task {
  points: Point[] = [];
  teacher: number[][] = []; // the teacher's scores for each training point
  heldOut: Point[] = [];
  heldOutTeacher: number[][] = [];
  rate = 0.0;
  epochs = 0;
  every = 1;
}

/** Gradient descent from all-zero weights on the cross-entropy between `targets` and the student's
 * probabilities at `temperature`. Returns the weights, one row (w_x, w_y, b) per class. */
function train(
  name: string,
  targets: number[][],
  temperature: number,
  task: Task,
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
): number[][] {
  const n = task.points.length;
  const classes = targets[0].length;
  const weights = Array.from({ length: classes }, () => [0.0, 0.0, 0.0]);
  for (let epoch = 1; epoch <= task.epochs; epoch++) {
    chart.add(name, epoch - 1, distance(weights, task.heldOut, task.heldOutTeacher));
    const slopes = Array.from({ length: classes }, () => [0.0, 0.0, 0.0]);
    for (let i = 0; i < n; i++) {
      const [x, y] = task.points[i];
      const p = soften(studentScores(weights, x, y), temperature);
      for (let k = 0; k < classes; k++) {
        // Softened scores have slopes 1/T as large; the customary factor T² keeps the step size comparable.
        const error = (p[k] - targets[i][k]) * temperature;
        slopes[k][0] += error * x;
        slopes[k][1] += error * y;
        slopes[k][2] += error;
      }
    }
    for (let k = 0; k < classes; k++) {
      for (let m = 0; m < 3; m++) {
        weights[k][m] -= (task.rate * slopes[k][m]) / n;
      }
    }
    if (epoch % task.every === 0 || epoch === task.epochs) {
      t.set('epoch', epoch);
      for (let k = 0; k < classes; k++) {
        plane.path(name + ', class ' + String(k + 1), region(plane, weights, k), true, COLOURS[k]);
      }
    }
  }
  chart.add(name, task.epochs, distance(weights, task.heldOut, task.heldOutTeacher));
  return weights;
}

/** Compare a trained student with the teacher on the held-out points. Returns the dots where their top classes differ. */
function judge(row: number, weights: number[][], task: Task, dots: number[], plane: TracedPlane, results: TracedGrid): number[] {
  const wrong: number[] = [];
  for (let i = 0; i < task.heldOut.length; i++) {
    const z = studentScores(weights, task.heldOut[i][0], task.heldOut[i][1]);
    if (topClass(z) !== topClass(task.heldOutTeacher[i])) {
      wrong.push(dots[i]);
    }
  }
  if (wrong.length > 0) {
    plane.markAll(wrong, 'rejected');
  }
  results.setReal(row, LOSS, distance(weights, task.heldOut, task.heldOutTeacher));
  results.set(row, WRONG, wrong.length);
  return wrong;
}

interface Input {
  plane: PlaneSpec;
  train: [number, number, number[]][];
  held_out: [number, number, number[]][];
  temperature: number;
  learning_rate: number;
  epochs: number;
  every: number;
}

export function run(input: Input, t: Tracer): void {
  const classes = input.train[0][2].length;
  for (let k = 0; k < classes; k++) {
    t.legend(COLOURS[k], 'Class ' + String(k + 1));
  }
  t.legend('rejected', 'Disagrees with the teacher');
  t.legend('pivot', 'Hard-label student');
  const temperature = input.temperature;
  const plane = t.plane('points', input.plane);
  const task = new Task();
  for (const [x, y, scores] of input.train) {
    const dot = plane.add(x, y);
    plane.group(dot, topClass(scores));
    task.points.push([x, y]);
    task.teacher.push([...scores]);
  }
  const dots: number[] = [];
  for (const [x, y, scores] of input.held_out) {
    const dot = plane.add(x, y, null, 'diamond');
    plane.group(dot, topClass(scores));
    task.heldOut.push([x, y]);
    task.heldOutTeacher.push([...scores]);
    dots.push(dot);
  }
  const chart = t.plot('distance from the teacher', ['hard labels', 'soft targets'], 'epoch', 'held-out cross-entropy');
  const results = t.table('results', ['hard labels', 'soft targets'], ['held-out loss', 'disagreements']);
  task.rate = input.learning_rate;
  task.epochs = input.epochs;
  task.every = input.every;

  // Student 1: only the teacher's top class for each point, as a 1 among 0s.
  const hard = task.teacher.map((scores) => Array.from({ length: classes }, (_, k) => (k === topClass(scores) ? 1.0 : 0.0)));
  t.set('temperature', 1);
  let weights = train('hard labels', hard, 1.0, task, plane, chart, t);
  const wrong = judge(0, weights, task, dots, plane, results);
  for (let k = 0; k < classes; k++) {
    // this student's regions stay on screen, in one colour, to compare with the next
    plane.path('hard labels, class ' + String(k + 1), region(plane, weights, k), true, 'pivot');
  }

  // Student 2: the same model from the same start, on the teacher's probabilities at the temperature.
  t.note("The same student starts again from zero, now on the teacher's softened probabilities");
  if (wrong.length > 0) {
    plane.markAll(wrong, 'idle');
  }
  const soft = task.teacher.map((scores) => soften(scores, temperature));
  t.set('temperature', temperature);
  weights = train('soft targets', soft, temperature, task, plane, chart, t);
  judge(1, weights, task, dots, plane, results);
}
