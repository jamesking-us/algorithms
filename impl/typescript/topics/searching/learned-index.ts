// Learned index: a model of "where in the sorted array is this key?" in place of a search tree.
//
// Fit a straight line of position against key by least squares and record the largest error it makes on
// the stored keys. A lookup predicts a position and binary-searches only the window of that many slots
// either side. The two-stage version uses the first line to choose one of a few second-stage lines, each
// fitted to its own stretch of keys and each with its own, smaller, error bound.
import type { PlaneSpec, TracedArray, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const KEYS = 0; // columns of the models table
const ERROR = 1;

/** position = slope * key + intercept, fitted to `count` keys, and wrong by at most `error` slots on them. */
class Line {
  readonly slope: number;
  readonly intercept: number;
  readonly count: number;
  error = 0;

  constructor(slope: number, intercept: number, count: number) {
    this.slope = slope;
    this.intercept = intercept;
    this.count = count;
  }
}

/** The slot the line predicts for a key, rounded and kept inside an array of `size` slots. */
function predict(line: Line, key: number, size: number): number {
  const p = line.slope * key + line.intercept;
  if (p <= 0.0) {
    return 0;
  }
  if (p >= size - 1) {
    return size - 1;
  }
  return Math.trunc(p + 0.5);
}

/** The least-squares line through the points (keys[i], i) for the `count` slots from `first` on. */
function fit(keys: number[], first: number, count: number, size: number): Line {
  if (count === 0) {
    return new Line(0.0, 0.0, 0);
  }
  let meanKey = 0.0;
  let meanSlot = 0.0;
  for (let i = first; i < first + count; i++) {
    meanKey += keys[i];
    meanSlot += i;
  }
  meanKey /= count;
  meanSlot /= count;
  let spread = 0.0; // the sum of (key - mean)^2
  let together = 0.0; // the sum of (key - mean) * (slot - mean)
  for (let i = first; i < first + count; i++) {
    spread += (keys[i] - meanKey) * (keys[i] - meanKey);
    together += (keys[i] - meanKey) * (i - meanSlot);
  }
  const slope = spread > 0.0 ? together / spread : 0.0;
  const line = new Line(slope, meanSlot - slope * meanKey, count);
  for (let i = first; i < first + count; i++) {
    const miss = Math.abs(i - predict(line, keys[i], size));
    if (miss > line.error) {
      line.error = miss;
    }
  }
  return line;
}

class LearnedIndex {
  private readonly t: Tracer;
  private readonly plane: TracedPlane;
  private readonly stages: number;
  private readonly leaves: number;
  private size: number;
  private readonly keys: TracedArray;
  private readonly models: TracedGrid;
  private readonly points: number[];
  private root = new Line(0.0, 0.0, 0);
  private leafLines: Line[] = [];
  private trainedSize = 0;
  stale = 0; // inserts since the models were fitted
  private slack = 0; // how many of those the error bounds have been widened for
  private readonly probes = [0, 0, 0]; // by binary search, by the one line, by the two stages
  private marked: number[] = []; // slots marked as found or missed

  constructor(keys: number[], capacity: number, stages: number, leaves: number, plane: TracedPlane, t: Tracer) {
    this.t = t;
    this.plane = plane;
    this.stages = stages;
    this.leaves = leaves;
    this.size = keys.length;
    this.keys = t.array('keys', [...keys, ...new Array<number>(capacity - keys.length).fill(0)]);
    if (capacity > keys.length) {
      this.keys.extent(keys.length, capacity);
    }
    const rows = stages === 2 ? ['one line', ...Array.from({ length: leaves }, (_, leaf) => `leaf ${leaf}`)] : ['line'];
    this.models = t.table('models', rows, ['keys', 'max error']);
    this.points = keys.map((key, i) => plane.add(key, i));
    this.train();
  }

  private stored(): number[] {
    return Array.from({ length: this.size }, (_, i) => this.keys.peek(i));
  }

  /** The line between two keys, moved up by `shift` slots, for drawing. */
  private segment(line: Line, low: number, high: number, shift: number): [number, number][] {
    return [
      [low, line.slope * low + line.intercept + shift],
      [high, line.slope * high + line.intercept + shift],
    ];
  }

  private showRoot(): void {
    const keys = this.stored();
    const bound = this.root.error + this.slack;
    const last = keys[keys.length - 1];
    this.models.set(0, KEYS, this.root.count);
    this.models.set(0, ERROR, bound);
    this.plane.path('line', this.segment(this.root, keys[0], last, 0), false, 'active');
    this.plane.path('upper bound', this.segment(this.root, keys[0], last, bound), false, 'frontier');
    this.plane.path('lower bound', this.segment(this.root, keys[0], last, -bound), false, 'frontier');
  }

  /** Fit the line to the keys as they are now and, with two stages, a line for each leaf. */
  train(): void {
    const keys = this.stored();
    this.trainedSize = this.size;
    this.stale = 0;
    this.slack = 0;
    this.root = fit(keys, 0, this.size, this.size);
    this.showRoot();
    this.leafLines = [];
    if (this.stages === 2) {
      // The first line is never steeper downhill than flat, so the keys of one leaf are next to each other.
      let start = 0;
      for (let leaf = 0; leaf < this.leaves; leaf++) {
        let end = start;
        while (end < this.size && this.leafOf(keys[end]) === leaf) {
          end += 1;
        }
        const line = fit(keys, start, end - start, this.size);
        this.leafLines.push(line);
        this.models.set(1 + leaf, KEYS, line.count);
        this.models.set(1 + leaf, ERROR, line.error);
        for (let i = start; i < end; i++) {
          this.plane.group(this.points[i], leaf);
        }
        if (end > start) {
          this.plane.path(`leaf ${leaf}`, this.segment(line, keys[start], keys[end - 1], 0), false, 'path');
        } else {
          this.plane.path(`leaf ${leaf}`, []);
        }
        start = end;
      }
    }
  }

  /** The second-stage line the first line sends a key to. */
  private leafOf(key: number): number {
    return Math.floor((predict(this.root, key, this.trainedSize) * this.leaves) / this.trainedSize);
  }

  /** Binary search for the key in slots lo..hi. Returns its slot, or -1, and the number of keys looked at. */
  private search(name: string, key: number, lo: number, hi: number): [number, number] {
    let probes = 0;
    let found = -1;
    this.keys.range(name, lo, hi);
    while (lo <= hi && found < 0) {
      const mid = Math.floor((lo + hi) / 2);
      probes += 1;
      const value = this.keys.get(mid);
      if (value === key) {
        found = mid;
      } else if (value < key) {
        lo = mid + 1;
        this.keys.range(name, lo, hi);
      } else {
        hi = mid - 1;
        this.keys.range(name, lo, hi);
      }
    }
    this.keys.range(name, 0, -1);
    return [found, probes];
  }

  /** Predict a slot for the key and search only within `bound` slots of it. */
  private window(name: string, key: number, line: Line, bound: number): [number, number] {
    const guess = predict(line, key, this.size);
    this.keys.pointer('predicted', guess);
    const lo = guess - bound > 0 ? guess - bound : 0;
    const hi = guess + bound < this.size - 1 ? guess + bound : this.size - 1;
    const result = this.search(name, key, lo, hi);
    this.keys.pointer('predicted', -1);
    return result;
  }

  /** Look the key up by binary search, by the one line and, with two stages, by a leaf's line.
   * Returns the slot each of them found, -1 for none. */
  lookup(key: number): number[] {
    this.t.set('looking for', key);
    let [found, probes] = this.search('binary search', key, 0, this.size - 1);
    const answers = [found];
    this.probes[0] += probes;
    this.t.set('probes: binary search', this.probes[0]);
    [found, probes] = this.window('one line', key, this.root, this.root.error + this.slack);
    answers.push(found);
    this.probes[1] += probes;
    this.t.set('probes: one line', this.probes[1]);
    if (this.stages === 2) {
      const line = this.leafLines[this.leafOf(key)];
      if (line.count === 0) {
        found = -1; // no stored key is sent to this leaf, so this one is not stored
        probes = 0;
      } else {
        [found, probes] = this.window('two stages', key, line, line.error);
      }
      answers.push(found);
      this.probes[2] += probes;
      this.t.set('probes: two stages', this.probes[2]);
    }
    const last = answers[answers.length - 1];
    if (last >= 0) {
      this.keys.mark(last, 'done');
      this.marked.push(last);
    } else if (answers[0] >= 0) {
      this.keys.mark(answers[0], 'target');
      this.marked.push(answers[0]);
      this.t.note(
        `${key} is stored in slot ${answers[0]}, but the model looked only where its old error bound ` +
          'allowed: the key is missed',
      );
    }
    return answers;
  }

  /** Put a new key in its sorted place. Every later key moves up one slot, and the models know nothing of it. */
  insert(key: number): void {
    for (const i of this.marked) {
      this.keys.mark(i, 'idle'); // the marks would stay behind while the keys move on
    }
    this.marked = [];
    let at = 0;
    while (at < this.size && this.keys.peek(at) < key) {
      at += 1;
    }
    for (let i = this.size; i > at; i--) {
      this.keys.set(i, this.keys.peek(i - 1));
    }
    this.keys.set(at, key);
    this.size += 1;
    for (let i = at; i < this.points.length; i++) {
      this.plane.move(this.points[i], this.plane.x(this.points[i]), i + 1);
    }
    this.points.splice(at, 0, this.plane.add(key, at));
    this.stale += 1;
    if (this.stages === 2) {
      this.t.note('A leaf\'s bound says nothing about a new key at its edge, so the two-stage model is fitted again');
      this.train();
    }
  }

  /** Allow for the inserts since training: each moved a stored key by at most one slot. */
  widen(): void {
    this.slack = this.stale;
    this.showRoot();
  }
}

type Operation = ['lookup' | 'insert', number] | ['widen' | 'retrain'];

interface Input {
  keys: number[];
  stages: number;
  leaves: number;
  plane: PlaneSpec;
  operations: Operation[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Fitted line');
  t.legend('frontier', 'Error bound');
  t.legend('path', 'Second-stage line');
  t.legend('done', 'Found');
  t.legend('target', 'Stored, but missed');
  const operations = input.operations;
  const inserts = operations.filter((operation) => operation[0] === 'insert').length;
  const plane = t.plane('positions', input.plane);
  const index = new LearnedIndex(input.keys, input.keys.length + inserts, input.stages, input.leaves, plane, t);
  for (const operation of operations) {
    if (operation[0] === 'lookup') {
      index.lookup(operation[1]);
    } else if (operation[0] === 'insert') {
      t.note(`Insert ${operation[1]}: the keys after it each move up one slot`);
      index.insert(operation[1]);
    } else if (operation[0] === 'widen') {
      t.note(`Widen the error bound by ${index.stale}, the number of inserts since the line was fitted`);
      index.widen();
    } else if (operation[0] === 'retrain') {
      t.note('Fit the model again to the keys as they are now');
      index.train();
    }
  }
}
