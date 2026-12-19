// Distance-vector routing: every router keeps its best known distance to every destination and the
// neighbour that route goes through. In each round, routers whose distances changed send their whole
// vector to their neighbours, and each router that hears something recomputes every distance as the
// cheapest link cost plus that neighbour's distance (Bellman-Ford, run by the routers themselves).
// Good news spreads quickly; after a link fails, routers can count to infinity, which is capped.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** The vector router u sends to neighbour v. With poisoned reverse, u tells v that destinations
 * it reaches through v are unreachable, so v never routes back through u. */
function advertisement(
  dist: number[][],
  via: number[][],
  u: number,
  v: number,
  infinity: number,
  poisonedReverse: boolean,
): number[] {
  const vector = [...dist[u]];
  if (poisonedReverse) {
    for (let d = 0; d < vector.length; d++) {
      if (d !== u && via[u][d] === v) {
        vector[d] = infinity;
      }
    }
  }
  return vector;
}

/** Show whether edge u-v carries a route to the watched destination: one way, both ways (a loop),
 * or not at all. */
function markRoute(g: TracedGraph, via: number[][], watch: number, u: number, v: number): void {
  const there = via[u][watch] === v;
  const back = via[v][watch] === u;
  g.markEdge(u, v, there && back ? 'path' : there || back ? 'tree' : 'idle');
}

/** Run rounds until no router's vector changes and no link change is left, or maxRounds.
 * changes lists [round, u, v, cost]: at the start of that round link u-v gets the new cost; a cost
 * of `infinity` takes the link down. Return every router's final distances. */
function distanceVector(
  g: TracedGraph,
  t: Tracer,
  infinity: number,
  watch: number,
  changes: number[][],
  poisonedReverse: boolean,
  maxRounds: number,
): number[][] {
  const n = g.size();
  const labels = Array.from({ length: n }, (_, u) => g.label(u));
  const table = t.table('distances', labels, labels); // row u: router u's distance to each destination
  const neighbours: number[][] = Array.from({ length: n }, () => []);
  for (const { u, v } of g.edges()) {
    neighbours[u].push(v);
    neighbours[v].push(u);
  }
  const dist: number[][] = Array.from({ length: n }, () => new Array<number>(n).fill(infinity));
  const via: number[][] = Array.from({ length: n }, () => new Array<number>(n).fill(-1)); // the neighbour each route goes through
  // heard[u][v]: v's last vector to u
  const heard: (number[] | null)[][] = Array.from({ length: n }, () => new Array<number[] | null>(n).fill(null));
  for (let u = 0; u < n; u++) {
    dist[u][u] = 0;
    via[u][u] = u;
    table.set(u, u, 0);
  }
  g.markNode(watch, 'target');
  g.setValue(watch, 0);

  let advertise = Array.from({ length: n }, (_, u) => u); // at first every router sends its vector
  let marked: number[][] = []; // cells that changed in the last round
  let rounds = 0;
  let nextChange = 0;
  while (rounds < maxRounds) {
    if (advertise.length === 0) {
      if (nextChange === changes.length) {
        t.note(`No vector changed in round ${rounds}: the tables have converged`);
        return dist;
      }
      t.note(`No vector changed in round ${rounds}: the tables have converged, until a link changes`);
      rounds = Math.max(rounds, changes[nextChange][0] - 1);
    }
    rounds += 1;
    t.set('round', rounds);
    const hears: boolean[] = new Array<boolean>(n).fill(false); // routers that must recompute

    while (nextChange < changes.length && changes[nextChange][0] <= rounds) {
      const [, u, v, cost] = changes[nextChange];
      nextChange += 1;
      g.setWeight(u, v, cost);
      if (cost >= infinity) {
        g.labelEdge(u, v, 'down');
        t.note(`The link ${labels[u]}-${labels[v]} goes down`);
      } else {
        g.labelEdge(u, v, null);
        t.note(`The link ${labels[u]}-${labels[v]} now costs ${cost}`);
      }
      hears[u] = true;
      hears[v] = true;
      for (const w of [u, v]) {
        if (!advertise.includes(w)) {
          advertise.push(w); // tell the new neighbour, if it is one, what it can reach
        }
      }
      advertise.sort((a, b) => a - b);
    }

    for (const u of advertise) {
      for (const v of neighbours[u]) {
        if (g.weight(u, v) < infinity) {
          g.inspect(u, v);
          heard[v][u] = advertisement(dist, via, u, v, infinity, poisonedReverse);
          hears[v] = true;
        }
      }
    }

    for (const [r, c] of marked) {
      table.mark(r, c, dist[r][c] >= infinity ? 'rejected' : 'idle');
    }
    marked = [];
    advertise = [];
    for (let u = 0; u < n; u++) {
      if (!hears[u]) {
        continue;
      }
      let changed = false;
      for (let d = 0; d < n; d++) {
        if (d === u) {
          continue;
        }
        let best = infinity;
        let hop = -1;
        for (const v of neighbours[u]) {
          const cost = Math.trunc(g.weight(u, v));
          const vector = heard[u][v];
          if (cost >= infinity || vector === null) {
            continue; // the link is down, or v has said nothing yet
          }
          const candidate = Math.min(cost + vector[d], infinity);
          if (candidate < best) {
            best = candidate;
            hop = v;
          }
        }
        if (best === dist[u][d] && hop === via[u][d]) {
          continue;
        }
        const old = via[u][d];
        dist[u][d] = best;
        via[u][d] = hop;
        changed = true;
        table.set(u, d, best);
        table.mark(u, d, 'frontier');
        marked.push([u, d]);
        if (d === watch) {
          g.setValue(u, best);
          if (old !== hop && old >= 0) {
            markRoute(g, via, watch, u, old);
          }
          if (old !== hop && hop >= 0) {
            markRoute(g, via, watch, u, hop);
          }
        }
      }
      if (changed) {
        advertise.push(u);
      }
    }
  }
  t.note(`Stopped after ${maxRounds} rounds`);
  return dist;
}

interface Input {
  graph: GraphSpec;
  infinity: number;
  watch: number;
  changes: number[][];
  poisoned_reverse: boolean;
  max_rounds: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Changed');
  t.legend('rejected', 'Unreachable');
  t.legend('tree', 'Route');
  t.legend('path', 'Routing loop');
  t.legend('target', 'Destination');
  const g = t.graph('network', input.graph);
  distanceVector(g, t, input.infinity, input.watch, input.changes, input.poisoned_reverse, input.max_rounds);
}
