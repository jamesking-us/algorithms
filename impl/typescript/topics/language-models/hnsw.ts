// HNSW: an index for approximate nearest-neighbour search. Every point is linked to a few near
// neighbours in layer 0, and a random few points are also linked in sparser layers above. A search
// hops greedily through the upper layers, then explores layer 0 with a small beam.
import { Prng, type TracedPlane, type Tracer } from '#algoviz';

const NAMES = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ';

/** A hierarchical navigable small world graph over points in the plane.
 *
 * A point has at most `m` links in each upper layer and 2 x m in layer 0. Links go both ways. */
class Hnsw {
  t: Tracer;
  m: number;
  efConstruction: number;
  prng: Prng;
  planes: TracedPlane[] = [];
  xs: number[] = [];
  ys: number[] = [];
  links: number[][][]; // links[layer][p]: p's neighbours there
  dot: number[][]; // dot[layer][p]: p's number on that layer's plane
  entry = -1; // where every search starts: a point of the top layer in use
  top = -1; // the top layer in use
  far: number[] = []; // squared distance from the query of the search in progress, or -1
  marker: number[]; // the query's dot on each plane
  measured = 0;

  constructor(t: Tracer, extent: number, layers: number, m: number, efConstruction: number, prng: Prng) {
    this.t = t;
    this.m = m;
    this.efConstruction = efConstruction;
    this.prng = prng;
    // One plane for each layer, the top layer first. Each is the square from 0 to `extent`.
    for (let layer = layers - 1; layer > -1; layer--) {
      const spec = { x_min: 0, x_max: extent, y_min: 0, y_max: extent, x_label: `layer ${layer}` };
      this.planes.unshift(t.plane(`layer ${layer}`, spec));
    }
    this.links = Array.from({ length: layers }, () => []);
    this.dot = Array.from({ length: layers }, () => []);
    this.marker = new Array<number>(layers).fill(-1);
  }

  // -- distances -----------------------------------------------------------------

  /** The squared distance between two points of the index. */
  between(a: number, b: number): number {
    const dx = this.xs[a] - this.xs[b];
    const dy = this.ys[a] - this.ys[b];
    return dx * dx + dy * dy;
  }

  /** Work out how far point p is from the query, unless this search has done so already. */
  measure(p: number, qx: number, qy: number, layer: number): void {
    if (this.far[p] >= 0.0) {
      return;
    }
    const dx = this.xs[p] - qx;
    const dy = this.ys[p] - qy;
    this.far[p] = dx * dx + dy * dy;
    this.measured++;
    this.planes[layer].pair(this.marker[layer], this.dot[layer][p]);
    this.t.set('distances measured', this.measured);
  }

  /** Is a nearer the query than b? Of two equally near, the one added first counts as nearer. */
  nearer(a: number, b: number): boolean {
    return this.far[a] < this.far[b] || (this.far[a] === this.far[b] && a < b);
  }

  /** Insert p into a list kept nearest first. */
  putInOrder(items: number[], p: number): void {
    let place = items.length;
    while (place > 0 && this.nearer(p, items[place - 1])) {
      place--;
    }
    items.splice(place, 0, p);
  }

  // -- searching one layer -------------------------------------------------------

  /** The up to `ef` nearest points to the query that a walk from `entries` finds in one layer, nearest first.
   *
   * `beam` holds the best found so far and `candidates` the points whose links are still to
   * be followed. With ef = 1 this is a greedy walk: move to a nearer neighbour until there is none. */
  searchLayer(qx: number, qy: number, entries: number[], ef: number, layer: number): number[] {
    const plane = this.planes[layer];
    const seen = new Array<boolean>(this.xs.length).fill(false);
    const beam: number[] = [];
    const candidates: number[] = [];
    for (const p of entries) {
      this.measure(p, qx, qy, layer);
      seen[p] = true;
      this.putInOrder(beam, p);
      this.putInOrder(candidates, p);
      plane.mark(this.dot[layer][p], 'frontier');
    }
    while (candidates.length > 0) {
      const c = candidates.shift()!;
      if (beam.length >= ef && this.nearer(beam[beam.length - 1], c)) {
        break; // every point still waiting is farther than the worst of the beam
      }
      plane.mark(this.dot[layer][c], 'active');
      for (const e of this.links[layer][c]) {
        if (seen[e]) {
          continue;
        }
        seen[e] = true;
        this.measure(e, qx, qy, layer);
        if (beam.length < ef || this.nearer(e, beam[beam.length - 1])) {
          this.putInOrder(beam, e);
          this.putInOrder(candidates, e);
          plane.mark(this.dot[layer][e], 'frontier');
          if (beam.length > ef) {
            const dropped = beam.pop()!;
            if (dropped !== c) {
              plane.mark(this.dot[layer][dropped], 'visited');
            }
          }
        } else {
          plane.mark(this.dot[layer][e], 'visited');
        }
      }
      plane.mark(this.dot[layer][c], beam.includes(c) ? 'frontier' : 'visited');
    }
    return beam;
  }

  // -- building ------------------------------------------------------------------

  /** The top layer of a new point: one layer higher with probability 1/m, again and again. */
  tossLevel(): number {
    let level = 0;
    while (level < this.planes.length - 1 && this.prng.nextInt(this.m) === 0) {
      level++;
    }
    return level;
  }

  capacity(layer: number): number {
    return layer === 0 ? 2 * this.m : this.m;
  }

  link(a: number, b: number, layer: number): void {
    this.links[layer][a].push(b);
    this.links[layer][b].push(a);
    this.planes[layer].path(linkName(a, b), [[this.xs[a], this.ys[a]], [this.xs[b], this.ys[b]]]);
  }

  unlink(a: number, b: number, layer: number): void {
    this.links[layer][a].splice(this.links[layer][a].indexOf(b), 1);
    this.links[layer][b].splice(this.links[layer][b].indexOf(a), 1);
    this.planes[layer].path(linkName(a, b), []);
  }

  /** Link the new point p to e. If e then has too many links, it gives up its longest one. */
  connect(p: number, e: number, layer: number): void {
    this.link(p, e, layer);
    if (this.links[layer][e].length > this.capacity(layer)) {
      let longest = this.links[layer][e][0];
      for (const other of this.links[layer][e]) {
        if (this.between(e, other) >= this.between(e, longest)) {
          longest = other;
        }
      }
      this.unlink(e, longest, layer);
    }
  }

  /** Add a point: toss for its top layer, find its nearest neighbours in each of its layers, link to them. */
  insert(x: number, y: number): number {
    const p = this.xs.length;
    this.xs.push(x);
    this.ys.push(y);
    const level = this.tossLevel();
    for (let layer = 0; layer < this.planes.length; layer++) {
      this.links[layer].push([]);
      this.dot[layer].push(-1);
    }
    for (let layer = level; layer > -1; layer--) {
      this.dot[layer][p] = this.planes[layer].add(x, y, NAMES[p]);
    }
    if (this.entry < 0) {
      this.entry = p;
      this.top = level;
      return p;
    }

    this.far = new Array<number>(this.xs.length).fill(-1.0);
    let nearest = [this.entry];
    this.t.pause(); // the searches of an insertion are not shown; the query at the end is shown in full
    for (let layer = this.top; layer > level; layer--) {
      nearest = this.searchLayer(x, y, nearest, 1, layer);
    }
    this.t.resume();
    for (let layer = Math.min(level, this.top); layer > -1; layer--) {
      this.t.pause();
      nearest = this.searchLayer(x, y, nearest, this.efConstruction, layer);
      this.t.resume();
      for (const e of nearest.slice(0, this.m)) {
        this.connect(p, e, layer);
      }
    }
    if (level > this.top) {
      this.entry = p;
      this.top = level;
    }
    return p;
  }

  // -- querying ------------------------------------------------------------------

  /** The up to `ef` nearest points the index finds for the query, nearest first. */
  search(qx: number, qy: number, ef: number): number[] {
    this.far = new Array<number>(this.xs.length).fill(-1.0);
    this.measured = 0;
    for (let layer = this.top; layer > -1; layer--) {
      this.marker[layer] = this.planes[layer].add(qx, qy, 'q', 'diamond');
      this.planes[layer].mark(this.marker[layer], 'target');
    }
    let nearest = [this.entry];
    for (let layer = this.top; layer > 0; layer--) {
      nearest = this.searchLayer(qx, qy, nearest, 1, layer);
    }
    return this.searchLayer(qx, qy, nearest, ef, 0);
  }
}

/** A link's name, the same whichever end it is seen from. */
function linkName(a: number, b: number): string {
  return `${NAMES[Math.min(a, b)]}-${NAMES[Math.max(a, b)]}`;
}

interface Input {
  extent: number;
  points: [number, number][];
  layers: number;
  m: number;
  ef_construction: number;
  seed: number;
  query: [number, number];
  ef: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'In the beam');
  t.legend('active', 'Following its links');
  t.legend('visited', 'Measured and passed over');
  t.legend('path', 'Answer');
  t.legend('done', 'True nearest, missed');
  t.legend('target', 'Query');
  const index = new Hnsw(t, input.extent, input.layers, input.m, input.ef_construction, new Prng(input.seed));
  for (const [x, y] of input.points) {
    index.insert(x, y);
  }
  t.set('points', input.points.length);
  if (index.entry < 0) {
    return;
  }

  const qx = input.query[0];
  const qy = input.query[1];
  t.set('ef', input.ef);
  const found = index.search(qx, qy, input.ef);
  const answer = found[0];
  index.planes[0].mark(index.dot[0][answer], 'path');

  // Brute force for comparison: measure every point. Only a strictly nearer one counts as a miss.
  let truth = answer;
  for (let p = 0; p < index.xs.length; p++) {
    const dp = (index.xs[p] - qx) * (index.xs[p] - qx) + (index.ys[p] - qy) * (index.ys[p] - qy);
    const dt = (index.xs[truth] - qx) * (index.xs[truth] - qx) + (index.ys[truth] - qy) * (index.ys[truth] - qy);
    if (dp < dt) {
      truth = p;
    }
  }
  t.set('brute force measures', index.xs.length);
  if (truth === answer) {
    t.note(`${NAMES[answer]} is the true nearest neighbour, found after measuring ${index.measured} of ${index.xs.length} points`);
  } else {
    index.planes[0].mark(index.dot[0][truth], 'done');
    t.note(`The search settled on ${NAMES[answer]}, but ${NAMES[truth]} is nearer: no link led from the beam to it`);
  }
}
