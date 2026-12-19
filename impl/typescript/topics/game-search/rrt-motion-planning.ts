// RRT motion planning: grow a tree from the start through free space by repeatedly picking a random
// point, finding the tree node nearest to it and taking one short step from that node towards the point.
// A step that would cross an obstacle is thrown away. When a node lands near the goal, the route is read
// back through the parents.
import { Prng, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

type Rectangle = number[]; // x_min, y_min, x_max, y_max

/** Newton's method, written out so that every language computes the same digits: start above the
 * root and step down until the steps stop getting smaller. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let root = x > 1.0 ? x : 1.0;
  while (true) {
    const closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

/** Whether the segment from a to b touches a rectangle. The segment is a + s (b - a) for s from 0 to 1;
 * each pair of opposite sides admits an interval of s, and the segment touches the rectangle exactly
 * when the two intervals and [0, 1] have a point in common. */
function crosses(ax: number, ay: number, bx: number, by: number, box: Rectangle): boolean {
  let enter = 0.0;
  let leave = 1.0;
  const sides: [number, number, number, number][] = [
    [ax, bx - ax, box[0], box[2]],
    [ay, by - ay, box[1], box[3]],
  ];
  for (const [start, delta, low, high] of sides) {
    if (delta === 0.0) {
      if (start < low || start > high) {
        return false; // parallel to these sides and outside them
      }
      continue;
    }
    let first = (low - start) / delta;
    let second = (high - start) / delta;
    if (first > second) {
      [first, second] = [second, first];
    }
    if (first > enter) {
      enter = first;
    }
    if (second < leave) {
      leave = second;
    }
    if (enter > leave) {
      return false;
    }
  }
  return true;
}

/** A length rounded to one decimal place, for showing. */
function onePlace(value: number): number {
  return Math.trunc(value * 10.0 + 0.5) / 10.0;
}

/** The tree being grown: every node is a point with a parent, and the start is node 0. */
class Tree {
  readonly plane: TracedPlane;
  readonly obstacles: Rectangle[];
  readonly goal: number[];
  readonly step: number;
  readonly goalRadius: number;
  readonly goalBias: number;
  readonly prng: Prng;
  readonly t: Tracer;
  readonly x: number[];
  readonly y: number[];
  readonly parent: number[];
  samples = 0;
  blocked = 0;
  readonly point: number[]; // the plane's number for each node
  readonly goalPoint: number;
  probe = -1; // the plane's number for the sample being shown, once there is one

  constructor(
    plane: TracedPlane,
    obstacles: Rectangle[],
    start: number[],
    goal: number[],
    step: number,
    goalRadius: number,
    goalBias: number,
    prng: Prng,
    t: Tracer,
  ) {
    this.plane = plane;
    this.obstacles = obstacles;
    this.goal = goal;
    this.step = step;
    this.goalRadius = goalRadius;
    this.goalBias = goalBias;
    this.prng = prng;
    this.t = t;
    this.x = [start[0]];
    this.y = [start[1]];
    this.parent = [-1];
    obstacles.forEach((box, k) => {
      const corners: [number, number][] = [
        [box[0], box[1]],
        [box[2], box[1]],
        [box[2], box[3]],
        [box[0], box[3]],
      ];
      plane.path(`obstacle ${k + 1}`, corners, true, 'visited');
    });
    this.point = [plane.add(start[0], start[1], 'start')];
    plane.mark(this.point[0], 'pivot');
    this.goalPoint = plane.add(goal[0], goal[1], 'goal');
    plane.mark(this.goalPoint, 'target');
  }

  /** A random point of the plane, or, with probability `goalBias`, the goal itself. */
  sample(): [number, number] {
    const towardsGoal = this.prng.nextDouble() < this.goalBias;
    if (towardsGoal) {
      return [this.goal[0], this.goal[1]];
    }
    const u = this.prng.nextDouble();
    const v = this.prng.nextDouble();
    const plane = this.plane;
    return [plane.xMin() + u * (plane.xMax() - plane.xMin()), plane.yMin() + v * (plane.yMax() - plane.yMin())];
  }

  /** The node closest to a point, by comparing squared distances; the earliest of equals. */
  nearest(x: number, y: number): number {
    let best = 0;
    let bestDistance = (this.x[0] - x) * (this.x[0] - x) + (this.y[0] - y) * (this.y[0] - y);
    for (let node = 1; node < this.x.length; node++) {
      const distance = (this.x[node] - x) * (this.x[node] - x) + (this.y[node] - y) * (this.y[node] - y);
      if (distance < bestDistance) {
        best = node;
        bestDistance = distance;
      }
    }
    return best;
  }

  /** Whether the straight segment from a to b stays clear of every obstacle. */
  free(ax: number, ay: number, bx: number, by: number): boolean {
    for (const box of this.obstacles) {
      if (crosses(ax, ay, bx, by, box)) {
        return false;
      }
    }
    return true;
  }

  /** One round: sample, find the nearest node, step towards the sample. Returns the new node, or
   * -1 if the step was blocked. */
  extend(detailed: boolean): number {
    const plane = this.plane;
    this.samples += 1;
    const [sx, sy] = this.sample();
    const near = this.nearest(sx, sy);
    if (detailed) {
      if (this.probe === -1) {
        this.probe = plane.add(sx, sy, 'sample', 'diamond');
        plane.mark(this.probe, 'active');
      } else {
        plane.move(this.probe, sx, sy);
      }
      plane.pair(this.probe, this.point[near]);
    }
    const dx = sx - this.x[near];
    const dy = sy - this.y[near];
    const squared = dx * dx + dy * dy;
    if (squared === 0.0) {
      return -1; // the sample is a node already
    }
    let nx = sx;
    let ny = sy;
    if (squared > this.step * this.step) {
      const scale = this.step / squareRoot(squared);
      nx = this.x[near] + dx * scale;
      ny = this.y[near] + dy * scale;
    }
    if (!this.free(this.x[near], this.y[near], nx, ny)) {
      this.blocked += 1;
      if (detailed) {
        plane.path(
          'blocked',
          [
            [this.x[near], this.y[near]],
            [nx, ny],
          ],
          false,
          'frontier',
        );
      }
      return -1;
    }
    this.x.push(nx);
    this.y.push(ny);
    this.parent.push(near);
    this.point.push(plane.add(nx, ny));
    const node = this.x.length - 1;
    plane.path(
      `edge ${node}`,
      [
        [this.x[near], this.y[near]],
        [nx, ny],
      ],
      false,
      'tree',
    );
    return node;
  }

  reached(node: number): boolean {
    const dx = this.x[node] - this.goal[0];
    const dy = this.y[node] - this.goal[1];
    return dx * dx + dy * dy <= this.goalRadius * this.goalRadius;
  }

  /** Extend the tree until a node is within reach of the goal. Returns that node, or -1 if the
   * samples run out. The first `detail` rounds show the sample and the nearest node. */
  grow(maxSamples: number, detail: number): number {
    const t = this.t;
    for (let i = 0; i < maxSamples; i++) {
      const detailed = this.samples < detail;
      const node = this.extend(detailed);
      if (detailed) {
        t.set('samples', this.samples);
      }
      if (node !== -1 && this.reached(node)) {
        return node;
      }
      if (detailed && this.samples === detail) {
        this.hideSample();
        t.note('Every round is the same. From here on only the nodes that are added are shown');
      }
    }
    return -1;
  }

  /** Take the sample and the last blocked step off the picture. */
  hideSample(): void {
    if (this.probe !== -1) {
      this.plane.remove(this.probe);
      this.probe = -1;
      if (this.blocked > 0) {
        this.plane.path('blocked', []);
      }
    }
  }

  /** The nodes from the start to a node, read back through the parents. */
  route(node: number): number[] {
    const nodes: number[] = [];
    while (node !== -1) {
      nodes.push(node);
      node = this.parent[node];
    }
    nodes.reverse();
    return nodes;
  }
}

/** Grow a tree for the input's map and return it with the route found (empty if there is none). */
function plan(input: Input, t: Tracer): [Tree, number[]] {
  t.legend('visited', 'Obstacle');
  t.legend('tree', 'Tree');
  t.legend('pivot', 'Start');
  t.legend('target', 'Goal');
  t.legend('active', 'Sample');
  t.legend('frontier', 'Blocked step');
  t.legend('path', 'Route');
  const plane = t.plane('space', input.plane);
  const tree = new Tree(
    plane,
    input.obstacles,
    input.start,
    input.goal,
    input.step,
    input.goal_radius,
    input.goal_bias,
    new Prng(input.seed),
    t,
  );
  const last = tree.grow(input.max_samples, input.detail);
  tree.hideSample();
  t.set('samples', tree.samples);
  t.set('nodes', tree.x.length);
  t.set('blocked steps', tree.blocked);
  if (last === -1) {
    t.note(`No node came within reach of the goal in ${tree.samples} samples: that is no proof that there is no route`);
    return [tree, []];
  }
  const nodes = tree.route(last);
  let length = 0.0;
  for (let k = 1; k < nodes.length; k++) {
    const dx = tree.x[nodes[k]] - tree.x[nodes[k - 1]];
    const dy = tree.y[nodes[k]] - tree.y[nodes[k - 1]];
    length += squareRoot(dx * dx + dy * dy);
  }
  plane.path(
    'route',
    nodes.map((node): [number, number] => [tree.x[node], tree.y[node]]),
    false,
    'path',
  );
  plane.markAll(
    nodes.slice(1).map((node) => tree.point[node]),
    'path',
  );
  t.set('route length', onePlace(length));
  t.note(
    `A node is within reach of the goal after ${tree.samples} samples. ` +
      `Its parents lead back to the start: a route of ${nodes.length - 1} steps`,
  );
  return [tree, nodes];
}

interface Input {
  plane: PlaneSpec;
  obstacles: Rectangle[];
  start: number[];
  goal: number[];
  step: number;
  goal_radius: number;
  goal_bias: number;
  seed: number;
  max_samples: number;
  detail: number;
}

export function run(input: Input, t: Tracer): void {
  plan(input, t);
}
