// Beam search: breadth-first search that keeps only the few most promising states at each level.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/**
 * Search outwards from `start` one level at a time, keeping at each level only the `width` states
 * that look closest to the goal by the estimate `guess`. Returns a path to the goal, or [] if the
 * beam runs dry: the states that would have led there were dropped on the way.
 */
export function beamSearch(graph: TracedGraph, guess: number[], start: number, goal: number, width: number, t: Tracer): number[] {
  const beam = t.queue('beam', 'map');
  const candidates = t.priorityQueue('candidates', 'map');
  const seen = new Array<boolean>(graph.size()).fill(false);
  const parent = new Array<number>(graph.size()).fill(-1);
  seen[start] = true;
  beam.push(start);
  graph.markNode(start, 'active');
  let level = 0;
  if (start === goal) {
    return goalPath(graph, parent, start, goal, level, t);
  }
  while (!beam.empty()) {
    level += 1;
    t.set('level', level);
    // Every state in the beam proposes the states one step on that have not been seen before.
    while (!beam.empty()) {
      const u = beam.pop();
      graph.markNode(u, 'visited');
      for (const v of graph.neighbors(u)) {
        if (!seen[v]) {
          seen[v] = true;
          parent[v] = u;
          candidates.push(v, guess[v]);
          graph.markNode(v, 'frontier');
        }
      }
    }
    // Only the best `width` of them go on; the rest are dropped for good.
    let kept = 0;
    while (!candidates.empty()) {
      const v = candidates.pop();
      if (kept < width) {
        kept += 1;
        beam.push(v);
        graph.markNode(v, 'active');
        graph.markEdge(parent[v], v, 'tree');
        if (v === goal) {
          return goalPath(graph, parent, start, goal, level, t);
        }
      } else {
        graph.markNode(v, 'rejected');
      }
    }
  }
  t.note(`The beam is empty after ${level} levels: every way to the goal went through a state that was dropped`);
  return [];
}

/** Follow the parents back from the goal and mark the path found. */
function goalPath(graph: TracedGraph, parent: number[], start: number, goal: number, level: number, t: Tracer): number[] {
  const path = [goal];
  while (path[path.length - 1] !== start) {
    path.push(parent[path[path.length - 1]]);
  }
  path.reverse();
  path.forEach((node, k) => {
    graph.markNode(node, 'path');
    if (k > 0) {
      graph.markEdge(path[k - 1], node, 'path');
    }
  });
  t.note(`The goal entered the beam at level ${level}: a path of ${path.length - 1} steps`);
  return path;
}

interface Input {
  map: GraphSpec;
  guess: number[];
  start: number;
  goal: number;
  width: number;
}

export function run(input: Input, t: Tracer): void {
  const graph = t.graph('map', input.map);
  const guess = input.guess;
  for (let node = 0; node < graph.size(); node++) {
    graph.setValue(node, guess[node]);
  }
  graph.markNode(input.goal, 'target');
  beamSearch(graph, guess, input.start, input.goal, input.width, t);
}
