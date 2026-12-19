// Random forest: grow several small decision trees, each on its own resample of the data and its own random features, and let them vote.
import { Prng, type PlaneSpec, type TracedNode, type TracedNodes, type TracedPlane, type Tracer } from '#algoviz';

const AXES = ['x', 'y'];

/** What one node of a tree does: the test `axis < threshold`, or in a leaf (axis -1) only a prediction. */
interface Rule {
  axis: number;
  threshold: number;
  prediction: number;
}

/** The part of the plane that reaches a node. */
interface Box {
  xLow: number;
  xHigh: number;
  yLow: number;
  yHigh: number;
}

function sum(values: number[]): number {
  let total = 0;
  for (const value of values) {
    total += value;
  }
  return total;
}

/** Gini impurity: the chance that two points drawn at random from the node are of different classes. */
function gini(counts: number[]): number {
  const total = sum(counts);
  let impurity = 1.0;
  for (const count of counts) {
    const share = count / total;
    impurity -= share * share;
  }
  return impurity;
}

/** The class with the most votes or points; the earliest of several equally common. */
function majority(counts: number[]): number {
  let best = 0;
  for (let c = 0; c < counts.length; c++) {
    if (counts[c] > counts[best]) {
      best = c;
    }
  }
  return best;
}

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.floor(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

/** The two ends of the line `axis = threshold` where it crosses the box. */
function boundary(axis: number, threshold: number, box: Box): [number, number][] {
  if (axis === 0) {
    return [
      [threshold, box.yLow],
      [threshold, box.yHigh],
    ];
  }
  return [
    [box.xLow, threshold],
    [box.xHigh, threshold],
  ];
}

function outline(box: Box): [number, number][] {
  return [
    [box.xLow, box.yLow],
    [box.xHigh, box.yLow],
    [box.xHigh, box.yHigh],
    [box.xLow, box.yHigh],
  ];
}

/** Classification trees over points of the plane, each grown on a bootstrap sample with one random feature per split. */
class Forest {
  readonly plane: TracedPlane;
  readonly nodes: TracedNodes;
  readonly t: Tracer;
  readonly points: number[];
  readonly labels: number[];
  readonly classes: number;
  readonly maxDepth: number;
  readonly prng: Prng;
  readonly rules: Rule[] = []; // indexed by node id
  readonly roots: TracedNode[] = [];
  lines: string[] = []; // the split lines of the tree being grown

  constructor(plane: TracedPlane, nodes: TracedNodes, t: Tracer, points: number[], labels: number[], maxDepth: number, prng: Prng) {
    this.plane = plane;
    this.nodes = nodes;
    this.t = t;
    this.points = points;
    this.labels = labels;
    this.classes = Math.max(...labels) + 1;
    this.maxDepth = maxDepth;
    this.prng = prng;
  }

  coordinate(i: number, axis: number): number {
    return axis === 0 ? this.plane.x(this.points[i]) : this.plane.y(this.points[i]);
  }

  /** How many of the points belong to each class, counting a point drawn twice twice. */
  counts(members: number[]): number[] {
    const counts = new Array<number>(this.classes).fill(0);
    for (const i of members) {
      counts[this.labels[i]] += 1;
    }
    return counts;
  }

  /**
   * The threshold on one axis, halfway between two neighbouring values, that leaves the purest two sides.
   *
   * Of equally good thresholds the lowest wins. null if every point has the same value on this axis.
   */
  bestThreshold(members: number[], axis: number): number | null {
    const values = [...new Set(members.map((i) => this.coordinate(i, axis)))].sort((a, b) => a - b);
    let best: number | null = null;
    let bestImpurity = 0.0;
    for (let k = 0; k < values.length - 1; k++) {
      const threshold = (values[k] + values[k + 1]) / 2.0;
      const below = this.counts(members.filter((i) => this.coordinate(i, axis) < threshold));
      const above = this.counts(members.filter((i) => this.coordinate(i, axis) >= threshold));
      const impurity = (sum(below) * gini(below) + sum(above) * gini(above)) / members.length;
      if (best === null || impurity < bestImpurity) {
        best = threshold;
        bestImpurity = impurity;
      }
    }
    return best;
  }

  leaf(members: number[], counts: number[], prediction: number): TracedNode {
    const node = this.nodes.create(members.length, String(prediction + 1));
    node.note(String(counts[prediction]) + ' of ' + String(members.length));
    node.mark('done');
    this.rules.push({ axis: -1, threshold: 0.0, prediction });
    return node;
  }

  /** Build the subtree for the sample `members`, which all lie in `box`, and hang it under `parent`. */
  grow(members: number[], box: Box, depth: number, parent: TracedNode, side: string): TracedNode {
    this.t.enter('grow', { depth, points: members.length });
    this.plane.path('region', outline(box), true, 'active');
    const counts = this.counts(members);
    const prediction = majority(counts);
    let threshold: number | null = null;
    let axis = 0;
    if (counts[prediction] < members.length && depth < this.maxDepth) {
      // The random part of a random forest: this split may only look at one feature, drawn at random.
      axis = this.prng.nextInt(2);
      this.t.set('feature', AXES[axis]);
      threshold = this.bestThreshold(members, axis);
    }
    if (threshold === null) {
      const node = this.leaf(members, counts, prediction);
      parent.setChild(side, node);
      this.t.exit();
      return node;
    }

    const test = AXES[axis] + ' < ' + decimal(threshold);
    const node = this.nodes.create(members.length, test);
    this.rules.push({ axis, threshold, prediction });
    parent.setChild(side, node);
    const name = 'tree ' + String(this.roots.length + 1) + ': ' + test;
    this.lines.push(name);
    this.plane.path(name, boundary(axis, threshold, box));

    const cut = threshold;
    const below = members.filter((i) => this.coordinate(i, axis) < cut);
    const above = members.filter((i) => this.coordinate(i, axis) >= cut);
    if (axis === 0) {
      this.grow(below, { xLow: box.xLow, xHigh: cut, yLow: box.yLow, yHigh: box.yHigh }, depth + 1, node, 'left');
      this.grow(above, { xLow: cut, xHigh: box.xHigh, yLow: box.yLow, yHigh: box.yHigh }, depth + 1, node, 'right');
    } else {
      this.grow(below, { xLow: box.xLow, xHigh: box.xHigh, yLow: box.yLow, yHigh: cut }, depth + 1, node, 'left');
      this.grow(above, { xLow: box.xLow, xHigh: box.xHigh, yLow: cut, yHigh: box.yHigh }, depth + 1, node, 'right');
    }
    this.t.exit();
    return node;
  }

  /** Grow one more tree on a bootstrap sample: n points drawn at random with replacement. Returns which were drawn. */
  plant(vote: TracedNode, whole: Box): boolean[] {
    const sample: number[] = [];
    for (let k = 0; k < this.points.length; k++) {
      sample.push(this.prng.nextInt(this.points.length));
    }
    const drawn = new Array<boolean>(this.points.length).fill(false);
    for (const i of sample) {
      drawn[i] = true;
    }
    // Points never drawn are "out of bag": this tree does not see them.
    const out = this.points.filter((_, i) => !drawn[i]);
    this.plane.markAll(this.points, 'idle');
    this.plane.markAll(out, 'rejected');
    this.t.set('out of bag', out.length);
    this.lines = [];
    const root = this.grow(sample, whole, 0, vote, 'tree ' + String(this.roots.length + 1));
    this.roots.push(root);
    this.plane.path('region', []);
    for (const name of this.lines) {
      this.plane.path(name, []);
    }
    return drawn;
  }

  /** Walk one tree from its root to a leaf, going left whenever the node's test passes. `name` shows the walk. */
  predictTree(root: TracedNode, x: number, y: number, name: string | null = null): number {
    let node = root;
    while (true) {
      if (name !== null) {
        this.nodes.pointer(name, node);
      }
      const rule = this.rules[node.id];
      if (rule.axis < 0) {
        return rule.prediction;
      }
      const value = rule.axis === 0 ? x : y;
      node = (value < rule.threshold ? node.left : node.right)!;
    }
  }

  /** The fraction of the trees so far that vote for class 2 at (x, y). */
  share(x: number, y: number): number {
    let votes = 0;
    for (const root of this.roots) {
      if (this.predictTree(root, x, y) === 1) {
        votes += 1;
      }
    }
    return votes / this.roots.length;
  }
}

interface Input {
  plane: PlaneSpec;
  points: [number, number, number][];
  trees: number;
  queries: [number, number][];
  max_depth: number;
  seed: number;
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
  const trees = input.trees;
  const nodes = t.nodes('forest', 'tree');
  const queries = input.queries;
  const columns: string[] = [];
  for (let k = 0; k < trees; k++) {
    columns.push('tree ' + String(k + 1));
  }
  columns.push('forest');
  const votes = t.table(
    'votes',
    queries.map((_, q) => 'query ' + String(q + 1)),
    columns,
  );
  t.set('depth limit', input.max_depth);

  const forest = new Forest(plane, nodes, t, points, labels, input.max_depth, new Prng(input.seed));
  const vote = nodes.create(trees, 'vote');
  forest.rules.push({ axis: -1, threshold: 0.0, prediction: 0 }); // the vote node is not a test
  const whole: Box = { xLow: plane.xMin(), xHigh: plane.xMax(), yLow: plane.yMin(), yHigh: plane.yMax() };
  const inBag: boolean[][] = [];
  for (let k = 0; k < trees; k++) {
    t.set('tree', k + 1);
    inBag.push(forest.plant(vote, whole));
    plane.setField(21, 21, (x, y) => forest.share(x, y));
  }
  plane.markAll(points, 'idle');
  t.set('feature', null);

  // Each point is judged by the trees that never saw it: an honest estimate of the error on new data.
  let wrong = 0;
  let judged = 0;
  for (let i = 0; i < points.length; i++) {
    const ballot = new Array<number>(forest.classes).fill(0);
    for (let k = 0; k < trees; k++) {
      if (!inBag[k][i]) {
        ballot[forest.predictTree(forest.roots[k], plane.x(points[i]), plane.y(points[i]))] += 1;
      }
    }
    if (sum(ballot) > 0) {
      judged += 1;
      if (majority(ballot) !== labels[i]) {
        wrong += 1;
      }
    }
  }
  t.set('out of bag', null);
  t.set('out-of-bag errors', String(wrong) + ' of ' + String(judged));

  for (let q = 0; q < queries.length; q++) {
    const x = queries[q][0];
    const y = queries[q][1];
    const query = plane.add(x, y, 'query ' + String(q + 1), 'diamond');
    const ballot = new Array<number>(forest.classes).fill(0);
    for (let k = 0; k < trees; k++) {
      const choice = forest.predictTree(forest.roots[k], x, y, 'query');
      votes.set(q, k, choice + 1);
      ballot[choice] += 1;
    }
    const winner = majority(ballot);
    votes.set(q, trees, winner + 1);
    votes.mark(q, trees, 'done');
    plane.group(query, winner);
  }
  if (queries.length > 0) {
    nodes.drop('query');
  }
}
