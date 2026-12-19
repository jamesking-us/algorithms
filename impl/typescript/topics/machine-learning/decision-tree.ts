// Decision tree: classify points by asking one "is this coordinate below that threshold?" question after another.
import type { PlaneSpec, TracedNode, TracedNodes, TracedPlane, Tracer } from '#algoviz';

const AXES = ['x', 'y'];

/** What one node of the tree does: the test `axis < threshold`, or in a leaf (axis -1) only a prediction. */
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

/** The class with the most points; the earliest of several equally common. */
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

/** A classification tree over points of the plane, grown greedily by Gini impurity. */
class DecisionTree {
  readonly plane: TracedPlane;
  readonly tree: TracedNodes;
  readonly t: Tracer;
  readonly points: number[];
  readonly labels: number[];
  readonly classes: number;
  readonly maxDepth: number;
  readonly rules: Rule[] = []; // indexed by node id
  splits = 0;

  constructor(plane: TracedPlane, tree: TracedNodes, t: Tracer, points: number[], labels: number[], maxDepth: number) {
    this.plane = plane;
    this.tree = tree;
    this.t = t;
    this.points = points;
    this.labels = labels;
    this.classes = Math.max(...labels) + 1;
    this.maxDepth = maxDepth;
  }

  coordinate(i: number, axis: number): number {
    return axis === 0 ? this.plane.x(this.points[i]) : this.plane.y(this.points[i]);
  }

  /** How many of the points belong to each class. */
  counts(members: number[]): number[] {
    const counts = new Array<number>(this.classes).fill(0);
    for (const i of members) {
      counts[this.labels[i]] += 1;
    }
    return counts;
  }

  /**
   * Try a threshold halfway between each two neighbouring values on each axis and keep the purest split.
   *
   * The impurity of a split is the Gini impurity of its two sides, weighted by their sizes.
   * Of equally good splits the first one tried wins. null if every point is in the same place.
   */
  bestSplit(members: number[], box: Box): Rule | null {
    let best: Rule | null = null;
    let bestImpurity = 0.0;
    for (let axis = 0; axis < 2; axis++) {
      const values = [...new Set(members.map((i) => this.coordinate(i, axis)))].sort((a, b) => a - b);
      for (let k = 0; k < values.length - 1; k++) {
        const threshold = (values[k] + values[k + 1]) / 2.0;
        const below = this.counts(members.filter((i) => this.coordinate(i, axis) < threshold));
        const above = this.counts(members.filter((i) => this.coordinate(i, axis) >= threshold));
        const impurity = (sum(below) * gini(below) + sum(above) * gini(above)) / members.length;
        this.plane.path('candidate', boundary(axis, threshold, box));
        this.t.set('impurity', impurity);
        if (best === null || impurity < bestImpurity) {
          best = { axis, threshold, prediction: -1 };
          bestImpurity = impurity;
          this.plane.path('best so far', boundary(axis, threshold, box), false, 'path');
        }
      }
    }
    if (best !== null) {
      this.plane.path('candidate', []);
      this.plane.path('best so far', []);
      this.t.set('impurity', bestImpurity);
    }
    return best;
  }

  /** Build the subtree for the points `members`, which all lie in `box`, and hang it under `parent`. */
  grow(members: number[], box: Box, depth: number, parent: TracedNode | null, side: string): TracedNode {
    this.t.enter('grow', { depth, points: members.length });
    this.plane.path('region', outline(box), true, 'active');
    const counts = this.counts(members);
    const prediction = majority(counts);
    let split: Rule | null = null;
    if (counts[prediction] < members.length && depth < this.maxDepth) {
      split = this.bestSplit(members, box);
    }

    if (split === null) {
      // A leaf: every point that arrives here is given the class most common among the training points.
      const node = this.tree.create(members.length, String(prediction + 1));
      node.note(String(counts[prediction]) + ' of ' + String(members.length));
      node.mark('done');
      this.rules.push({ axis: -1, threshold: 0.0, prediction });
      if (parent !== null) {
        parent.setChild(side, node);
      }
      this.t.exit();
      return node;
    }

    const test = AXES[split.axis] + ' < ' + decimal(split.threshold);
    const node = this.tree.create(members.length, test);
    this.rules.push({ axis: split.axis, threshold: split.threshold, prediction });
    if (parent !== null) {
      parent.setChild(side, node);
    }
    this.splits += 1;
    this.plane.path('split ' + String(this.splits) + ': ' + test, boundary(split.axis, split.threshold, box));

    // Points that pass the test go left, the rest go right, and each side is grown on its own.
    const s = split;
    const below = members.filter((i) => this.coordinate(i, s.axis) < s.threshold);
    const above = members.filter((i) => this.coordinate(i, s.axis) >= s.threshold);
    if (s.axis === 0) {
      this.grow(below, { xLow: box.xLow, xHigh: s.threshold, yLow: box.yLow, yHigh: box.yHigh }, depth + 1, node, 'left');
      this.grow(above, { xLow: s.threshold, xHigh: box.xHigh, yLow: box.yLow, yHigh: box.yHigh }, depth + 1, node, 'right');
    } else {
      this.grow(below, { xLow: box.xLow, xHigh: box.xHigh, yLow: box.yLow, yHigh: s.threshold }, depth + 1, node, 'left');
      this.grow(above, { xLow: box.xLow, xHigh: box.xHigh, yLow: s.threshold, yHigh: box.yHigh }, depth + 1, node, 'right');
    }
    this.t.exit();
    return node;
  }

  /** Walk from the root to a leaf, going left whenever the node's test passes. `name` shows the walk. */
  predict(root: TracedNode, x: number, y: number, name: string | null = null): number {
    let node = root;
    while (true) {
      if (name !== null) {
        this.tree.pointer(name, node);
      }
      const rule = this.rules[node.id];
      if (rule.axis < 0) {
        return rule.prediction;
      }
      const value = rule.axis === 0 ? x : y;
      node = (value < rule.threshold ? node.left : node.right)!;
    }
  }

  /** How many of the training points the tree gets wrong. */
  trainingErrors(root: TracedNode): number {
    let wrong = 0;
    for (let i = 0; i < this.points.length; i++) {
      if (this.predict(root, this.coordinate(i, 0), this.coordinate(i, 1)) !== this.labels[i]) {
        wrong += 1;
      }
    }
    return wrong;
  }
}

interface Input {
  plane: PlaneSpec;
  points: [number, number, number][];
  max_depth: number;
  queries: [number, number][];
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
  const tree = t.nodes('tree', 'tree');
  t.set('depth limit', input.max_depth);

  const model = new DecisionTree(plane, tree, t, points, labels, input.max_depth);
  const whole: Box = { xLow: plane.xMin(), xHigh: plane.xMax(), yLow: plane.yMin(), yHigh: plane.yMax() };
  const root = model.grow([...points.keys()], whole, 0, null, '');
  plane.path('region', []);
  t.set('impurity', null);
  t.set('training errors', model.trainingErrors(root));

  for (const [x, y] of input.queries) {
    const query = plane.add(x, y, 'query', 'diamond');
    plane.group(query, model.predict(root, x, y, 'query'));
  }
  if (input.queries.length > 0) {
    tree.drop('query');
  }
}
