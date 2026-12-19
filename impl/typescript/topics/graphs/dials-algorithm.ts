// Dial's algorithm: Dijkstra for small whole-number weights, with a ring of buckets in place of the priority queue.
import type { GraphSpec, TracedBuckets, TracedGraph, Tracer } from '#algoviz';

const INFINITY = Infinity;

/** The position of node in a bucket. */
function find(buckets: TracedBuckets, bucket: number, node: number): number {
  let i = 0;
  while (buckets.peekKey(bucket, i) !== node) {
    i += 1;
  }
  return i;
}

/**
 * Return the cost of the cheapest route from source to each node (infinity if none).
 *
 * Every weight must be a whole number from 0 to the largest weight C. A node waits in the bucket for
 * its distance modulo C + 1: the distances waiting at any moment span at most C + 1 values, so each
 * bucket only ever holds nodes at one distance.
 */
export function dial(g: TracedGraph, t: Tracer, source: number): number[] {
  let largest = 0;
  for (const { weight: w } of g.edges()) {
    largest = Math.max(largest, w);
  }
  const buckets = t.buckets('buckets', largest + 1);
  t.note(`The largest weight is ${largest}, so ${largest + 1} buckets: a node at distance d waits in bucket d mod ${largest + 1}`);
  const dist = new Array<number>(g.size()).fill(INFINITY);
  const parent = new Array<number>(g.size()).fill(-1);

  dist[source] = 0;
  g.setValue(source, 0);
  g.markNode(source, 'frontier');
  buckets.put(0, source, 0, g.label(source));
  let waiting = 1;
  let d = 0; // the distance whose bucket is being emptied
  while (waiting > 0) {
    const b = d % (largest + 1);
    t.set('distance', d);
    buckets.probe(b);
    while (buckets.size(b) > 0) {
      const u = buckets.peekKey(b, 0);
      buckets.remove(b, 0);
      waiting -= 1;
      g.markNode(u, 'active');
      for (const v of g.neighbors(u)) {
        const candidate = d + g.weight(u, v);
        if (candidate < dist[v]) {
          if (dist[v] !== INFINITY) { // v is waiting already: it moves to an earlier bucket
            g.markEdge(parent[v], v, 'idle');
            const old = dist[v] % (largest + 1);
            buckets.remove(old, find(buckets, old, v));
            waiting -= 1;
          }
          dist[v] = candidate;
          parent[v] = u;
          g.setValue(v, candidate);
          g.markEdge(u, v, 'tree');
          g.markNode(v, 'frontier');
          buckets.put(candidate % (largest + 1), v, candidate, g.label(v));
          waiting += 1;
        }
      }
      g.markNode(u, 'done');
    }
    d += 1;
  }
  return dist;
}

export function run(input: { graph: GraphSpec; source: number }, t: Tracer): void {
  dial(t.graph('g', input.graph), t, input.source);
}
