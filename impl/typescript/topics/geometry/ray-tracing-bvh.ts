// Ray tracing with a bounding-volume hierarchy, in two dimensions.
//
// A ray is cast from the eye through each point of a screen, and the question is always the same: which
// shape does it hit first? Testing every shape for every ray is too slow. The hierarchy wraps the shapes
// in boxes, and boxes in bigger boxes: a ray that misses a box cannot hit anything inside it, so one
// cheap test rules out the whole subtree. The shapes here are circles and the boxes are upright
// rectangles.
import { fmath, type PlaneSpec, type TracedNode, type TracedNodes, type TracedPlane, type Tracer } from '#algoviz';

const TAU = 6.283185307179586;
const SIDES = 16; // a circle is drawn as a polygon of this many sides
const FAR = 1.0e30; // further than any ray travels

/**
 * The square root by Newton's iteration, written out so that all four languages get the same digits.
 * In your own code, call the library's sqrt.
 */
function squareRoot(value: number): number {
  if (value <= 0.0) {
    return 0.0;
  }
  let root = (value + 1.0) / 2.0; // never below the true root
  for (let i = 0; i < 60; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

/**
 * How far along the ray from (ox, oy) in direction (dx, dy) it enters the box [x0, y0, x1, y1], in units
 * of the direction's length; -1 if it misses. The slab test: the ray is inside the box while it is between
 * the two vertical sides and between the two horizontal sides at once.
 */
function entersBox(box: number[], ox: number, oy: number, dx: number, dy: number): number {
  let near = 0.0;
  let far = FAR;
  const slabs: [number, number, number, number][] = [[box[0], box[2], ox, dx], [box[1], box[3], oy, dy]];
  for (const [low, high, o, d] of slabs) {
    if (d === 0.0) {
      if (o < low || o > high) {
        return -1.0;
      }
    } else {
      let first = (low - o) / d;
      let second = (high - o) / d;
      if (first > second) {
        [first, second] = [second, first];
      }
      if (first > near) {
        near = first;
      }
      if (second < far) {
        far = second;
      }
    }
    if (near > far) {
      return -1.0;
    }
  }
  return near;
}

/**
 * How far along the ray it first meets the circle [cx, cy, r]; -1 if it never does. The points of the
 * ray at distance t are on the circle where a quadratic in t is zero.
 */
function hitsCircle(circle: number[], ox: number, oy: number, dx: number, dy: number): number {
  const fx = ox - circle[0];
  const fy = oy - circle[1];
  const a = dx * dx + dy * dy;
  const b = 2.0 * (fx * dx + fy * dy);
  const c = fx * fx + fy * fy - circle[2] * circle[2];
  const discriminant = b * b - 4.0 * a * c;
  if (discriminant < 0.0) {
    return -1.0;
  }
  const root = squareRoot(discriminant);
  let t = (-b - root) / (2.0 * a);
  if (t < 0.0) {
    t = (-b + root) / (2.0 * a); // the eye is inside the circle
  }
  return t >= 0.0 ? t : -1.0;
}

/** A binary tree of boxes over the circles. Every leaf holds one circle. */
class Hierarchy {
  circles: number[][];
  split: string;
  plane: TracedPlane;
  t: Tracer;
  nodes: TracedNodes;
  box: number[][] = []; // by node number
  leaf: number[] = []; // the circle in a leaf; -1 for an inner node
  handle: TracedNode[] = [];
  boxTests = 0;
  circleTests = 0;
  depth = 0; // boxes on the longest way down
  root: TracedNode;

  constructor(circles: number[][], split: string, plane: TracedPlane, t: Tracer) {
    this.circles = circles;
    this.split = split;
    this.plane = plane;
    this.t = t;
    this.nodes = t.nodes('hierarchy', 'tree');
    this.root = this.build([...circles.keys()], 1);
  }

  /** The smallest upright box round the given circles. */
  bounds(members: number[]): number[] {
    let box = [FAR, FAR, -FAR, -FAR];
    for (const i of members) {
      const [cx, cy, r] = this.circles[i];
      box = [Math.min(box[0], cx - r), Math.min(box[1], cy - r), Math.max(box[2], cx + r), Math.max(box[3], cy + r)];
    }
    return box;
  }

  drawBox(node: TracedNode, state: string): void {
    const [x0, y0, x1, y1] = this.box[node.id];
    this.plane.path(`box ${node.id}`, [[x0, y0], [x1, y0], [x1, y1], [x0, y1]], true, state);
  }

  /** Box the given circles, then split them in two along the axis their centres spread furthest on. */
  build(members: number[], level: number): TracedNode {
    if (level > this.depth) {
      this.depth = level;
    }
    let node: TracedNode;
    if (members.length === 1) {
      node = this.nodes.create(members[0], `c${members[0]}`);
    } else {
      node = this.nodes.create(members.length, String(members.length));
    }
    this.handle.push(node);
    this.box.push(this.bounds(members));
    this.leaf.push(members.length === 1 ? members[0] : -1);
    this.drawBox(node, 'frontier');
    if (members.length > 1) {
      const xs = members.map((i) => this.circles[i][0]);
      const ys = members.map((i) => this.circles[i][1]);
      const axis = Math.max(...xs) - Math.min(...xs) >= Math.max(...ys) - Math.min(...ys) ? 0 : 1;
      const ordered = [...members].sort((i, j) => this.circles[i][axis] - this.circles[j][axis] || i - j);
      let cut = Math.floor(ordered.length / 2); // the median: half the circles on each side
      if (this.split === 'midpoint') { // cut space in half instead, whatever that does to the counts
        const low = this.circles[ordered[0]][axis];
        const high = this.circles[ordered[ordered.length - 1]][axis];
        const middle = (low + high) / 2.0;
        const below = ordered.filter((i) => this.circles[i][axis] < middle).length;
        if (below > 0 && below < ordered.length) {
          cut = below;
        }
      }
      const left = this.build(ordered.slice(0, cut), level + 1);
      const right = this.build(ordered.slice(cut), level + 1);
      node.setChildren([left, right]);
    }
    return node;
  }

  /** The first circle the ray hits and how far along, or (-1, -1). With `follow`, every test is shown. */
  trace(ox: number, oy: number, dx: number, dy: number, follow: boolean): [number, number] {
    let best = -1;
    let bestT = -1.0;
    const stack = [this.root];
    const marked: TracedNode[] = [];
    let told = false;
    while (stack.length > 0) {
      const node = stack.pop()!;
      this.boxTests += 1;
      const entry = entersBox(this.box[node.id], ox, oy, dx, dy);
      const skip = entry < 0.0 || (best >= 0 && entry > bestT);
      if (follow) {
        marked.push(node);
        this.nodes.pointer('testing', node);
        if (skip) {
          node.mark('target');
          this.drawBox(node, 'target');
          if (entry >= 0.0 && !told) {
            told = true;
            this.t.note(`The ray enters this box only after its hit on circle ${best}: nothing inside can be nearer`);
          }
        } else {
          node.mark('visited');
          this.drawBox(node, 'visited');
        }
      }
      if (skip) {
        continue;
      }
      const circle = this.leaf[node.id];
      if (circle >= 0) {
        this.circleTests += 1;
        const hit = hitsCircle(this.circles[circle], ox, oy, dx, dy);
        if (hit >= 0.0 && (best < 0 || hit < bestT)) {
          best = circle;
          bestT = hit;
          if (follow) {
            node.mark('done');
          }
        }
        continue;
      }
      const [left, right] = node.children();
      // Look first in the child whose box centre is nearer along the ray: a hit there may rule the other out.
      if (this.along(left, ox, oy, dx, dy) <= this.along(right, ox, oy, dx, dy)) {
        stack.push(right);
        stack.push(left);
      } else {
        stack.push(left);
        stack.push(right);
      }
    }
    if (follow) {
      this.nodes.drop('testing');
      this.t.set('boxes tested for the followed ray', marked.length);
      for (const node of marked) {
        node.mark('idle');
        this.drawBox(node, 'frontier');
      }
    }
    return [best, bestT];
  }

  /** How far along the ray's direction the centre of the node's box lies. */
  along(node: TracedNode, ox: number, oy: number, dx: number, dy: number): number {
    const [x0, y0, x1, y1] = this.box[node.id];
    return ((x0 + x1) / 2.0 - ox) * dx + ((y0 + y1) / 2.0 - oy) * dy;
  }
}

interface Input {
  plane: PlaneSpec;
  circles: number[][];
  eye: [number, number];
  screen: [[number, number], [number, number]];
  split: string;
  rays: number;
  follow: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Bounding box');
  t.legend('visited', 'Box the ray enters');
  t.legend('target', 'Box ruled out: subtree skipped');
  t.legend('done', 'Circle hit');
  t.legend('path', 'Ray');
  const circles = input.circles.map((circle) => [...circle]);
  const plane = t.plane('scene', input.plane);
  circles.forEach(([cx, cy, r], i) => {
    const outline: [number, number][] = [];
    for (let k = 0; k < SIDES; k++) {
      outline.push([cx + r * fmath.cos(TAU * k / SIDES), cy + r * fmath.sin(TAU * k / SIDES)]);
    }
    plane.path(`circle ${i}`, outline, true);
  });
  const ox = input.eye[0];
  const oy = input.eye[1];
  plane.add(ox, oy, 'eye', 'diamond');
  const sx0 = input.screen[0][0];
  const sy0 = input.screen[0][1];
  const sx1 = input.screen[1][0];
  const sy1 = input.screen[1][1];
  plane.path('screen', [[sx0, sy0], [sx1, sy1]]);
  const hierarchy = new Hierarchy(circles, input.split, plane, t);
  t.set('depth of the tree', hierarchy.depth);
  const rays = input.rays;
  const world = [input.plane.x_min, input.plane.y_min, input.plane.x_max, input.plane.y_max];
  const chart = t.plot('tests', ['with the hierarchy', 'one by one'], 'ray', 'tests');
  const followed = input.follow;
  if (followed >= 0) {
    const dx = sx0 + (sx1 - sx0) * followed / (rays - 1) - ox;
    const dy = sy0 + (sy1 - sy0) * followed / (rays - 1) - oy;
    t.note(`Follow ray ${followed} down the tree: test a box, and go inside only if the ray enters it`);
    const reach = leavesAt(world, ox, oy, dx, dy);
    plane.path(`ray ${followed}`, [[ox, oy], [ox + dx * reach, oy + dy * reach]], false, 'path');
    hierarchy.trace(ox, oy, dx, dy, true);
    hierarchy.boxTests = 0; // this ray is traced again in its turn
    hierarchy.circleTests = 0;
  }
  for (let ray = 0; ray < rays; ray++) { // one ray through each point of the screen
    const dx = sx0 + (sx1 - sx0) * ray / (rays - 1) - ox;
    const dy = sy0 + (sy1 - sy0) * ray / (rays - 1) - oy;
    const before = hierarchy.boxTests + hierarchy.circleTests;
    const [circle, distance] = hierarchy.trace(ox, oy, dx, dy, false);
    const reach = circle >= 0 ? distance : leavesAt(world, ox, oy, dx, dy);
    plane.path(`ray ${ray}`, [[ox, oy], [ox + dx * reach, oy + dy * reach]], false, 'path');
    if (circle >= 0) {
      plane.add(ox + dx * reach, oy + dy * reach);
    }
    chart.add('with the hierarchy', ray, hierarchy.boxTests + hierarchy.circleTests - before);
    chart.add('one by one', ray, circles.length);
    t.set('box tests', hierarchy.boxTests);
    t.set('circle tests', hierarchy.circleTests);
    t.set('one by one would test', (ray + 1) * circles.length);
  }
}

/** How far along the ray it leaves the picture, for drawing a ray that hits nothing. */
function leavesAt(world: number[], ox: number, oy: number, dx: number, dy: number): number {
  let far = FAR;
  const slabs: [number, number, number, number][] = [[world[0], world[2], ox, dx], [world[1], world[3], oy, dy]];
  for (const [low, high, o, d] of slabs) {
    if (d !== 0.0) {
      const first = (low - o) / d;
      let second = (high - o) / d;
      if (first > second) {
        second = first;
      }
      if (second < far) {
        far = second;
      }
    }
  }
  return far < FAR ? far : 0.0;
}
