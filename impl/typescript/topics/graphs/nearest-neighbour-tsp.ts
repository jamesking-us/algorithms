// Nearest-neighbour tour: always travel to the closest city not yet visited, then improve the tour with 2-opt.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** The length of the closed tour, including the leg from the last city back to the first. */
function tourLength(g: TracedGraph, tour: number[]): number {
  let total = 0;
  for (let i = 0; i < tour.length; i++) {
    total += g.weight(tour[i], tour[(i + 1) % tour.length]);
  }
  return total;
}

/** Build a tour from start by always moving to the nearest unvisited city. Ties go to the earlier edge. */
function nearestNeighbour(g: TracedGraph, t: Tracer, start: number): number[] {
  const visited = new Array<boolean>(g.size()).fill(false);
  const tour = [start];
  visited[start] = true;
  g.markNode(start, 'active');
  g.setValue(start, 1);
  let current = start;
  let length = 0;
  while (tour.length < g.size()) {
    let nearest = -1;
    for (const v of g.neighbors(current)) {
      if (!visited[v] && (nearest === -1 || g.weight(current, v) < g.weight(current, nearest))) {
        nearest = v;
      }
    }
    g.markNode(current, 'done');
    g.markEdge(current, nearest, 'path');
    visited[nearest] = true;
    tour.push(nearest);
    g.setValue(nearest, tour.length);
    g.markNode(nearest, 'active');
    length += g.weight(current, nearest);
    t.set('tour length', length);
    current = nearest;
  }
  g.markNode(current, 'done');
  g.markEdge(current, start, 'path'); // every city is visited: go home
  length += g.weight(current, start);
  t.set('tour length', length);
  return tour;
}

/** Exchange two legs of the tour for two shorter ones, again and again, until no exchange helps. */
function twoOpt(g: TracedGraph, t: Tracer, tour: number[]): void {
  const n = tour.length;
  let length = tourLength(g, tour);
  let improved = true;
  while (improved) {
    improved = false;
    for (let i = 0; i < n - 2; i++) {
      for (let j = i + 2; j < n; j++) {
        if (i === 0 && j === n - 1) {
          continue; // these two legs meet at the first city: there is nothing to exchange
        }
        const a = tour[i];
        const b = tour[i + 1];
        const c = tour[j];
        const d = tour[(j + 1) % n];
        g.markEdge(a, b, 'active');
        g.markEdge(c, d, 'active');
        // Replace the legs a-b and c-d by a-c and b-d: is that shorter?
        g.inspect(a, c);
        g.inspect(b, d);
        const change = g.weight(a, c) + g.weight(b, d) - g.weight(a, b) - g.weight(c, d);
        if (change < 0) {
          g.markEdge(a, b, 'idle');
          g.markEdge(c, d, 'idle');
          g.markEdge(a, c, 'path');
          g.markEdge(b, d, 'path');
          tour.splice(i + 1, j - i, ...tour.slice(i + 1, j + 1).reverse()); // the cities from b to c, in reverse
          for (let k = i + 1; k < j + 1; k++) {
            g.setValue(tour[k], k + 1);
          }
          length += change;
          t.set('tour length', length);
          improved = true;
        } else {
          g.markEdge(a, b, 'path');
          g.markEdge(c, d, 'path');
        }
      }
    }
  }
}

/** Return a tour through every city, starting and ending at start. */
export function planTour(g: TracedGraph, t: Tracer, start: number): number[] {
  const tour = nearestNeighbour(g, t, start);
  const greedy = tourLength(g, tour);
  t.set('nearest-neighbour length', greedy);
  t.note(`The nearest-neighbour tour is ${greedy} long. Now try every exchange of two legs`);
  twoOpt(g, t, tour);
  const shorter = greedy - tourLength(g, tour);
  if (shorter > 0) {
    t.note(`No exchange helps any more: 2-opt made the tour ${shorter} shorter`);
  } else {
    t.note('No exchange helps: the nearest-neighbour tour was already 2-optimal');
  }
  return tour;
}

export function run(input: { graph: GraphSpec; start: number }, t: Tracer): void {
  const g = t.graph('map', input.graph);
  planTour(g, t, input.start);
}
