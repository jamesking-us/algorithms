// Eulerian path: Hierholzer's algorithm walks until it is stuck, then backs up to pick up the edges it missed.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/** Return the nodes of a walk that uses every edge exactly once, or [] if there is no such walk. */
export function eulerianTrail(g: TracedGraph, t: Tracer): number[] {
  const n = g.size();
  const ends: [number, number][] = g.edges().map((e) => [e.u, e.v]);
  const touching: number[][] = Array.from({ length: n }, () => []); // the edges at each node
  ends.forEach(([u, v], k) => {
    touching[u].push(k);
    touching[v].push(k);
  });

  // A walk enters and leaves a node in pairs of edges, so only its two ends may have an odd number.
  const unused = touching.map((edges) => edges.length); // edges at each node that the walk has not used yet
  for (let u = 0; u < n; u++) {
    g.setValue(u, unused[u]);
  }
  const odd: number[] = [];
  for (let u = 0; u < n; u++) {
    if (unused[u] % 2 === 1) {
      odd.push(u);
    }
  }
  for (const u of odd) {
    g.markNode(u, 'target');
  }
  t.set('odd nodes', odd.length);
  if (odd.length > 2) {
    t.note(
      `${odd.length} nodes have an odd number of edges. A walk uses up the edges of every node ` +
        'it passes through two at a time, so only its two ends can be odd: no walk uses every edge once',
    );
    return [];
  }
  let start: number;
  if (odd.length === 2) {
    t.note(`Two nodes are odd, so the walk must start at one and end at the other. Start at ${g.label(odd[0])}`);
    start = odd[0];
  } else {
    t.note('No node is odd, so the walk can start anywhere and will end where it started');
    start = 0;
    while (start < n - 1 && unused[start] === 0) {
      start += 1;
    }
  }

  const used = new Array<boolean>(ends.length).fill(false);
  const looked = new Array<number>(n).fill(0); // how many of each node's edges the walk has already looked at
  const stack = t.stack('stack', 'g');
  const trail = t.list('trail', 'g');
  stack.push(start);
  g.markNode(start, 'active');
  while (!stack.empty()) {
    const u = stack.top();
    while (looked[u] < touching[u].length && used[touching[u][looked[u]]]) {
      looked[u] += 1;
    }
    if (looked[u] < touching[u].length) {
      // Walk on along an unused edge.
      const k = touching[u][looked[u]];
      const v = ends[k][0] === u ? ends[k][1] : ends[k][0];
      used[k] = true;
      g.markEdge(u, v, 'tree');
      unused[u] -= 1;
      g.setValue(u, unused[u]);
      unused[v] -= 1;
      g.setValue(v, unused[v]);
      g.markNode(u, 'frontier');
      stack.push(v);
      g.markNode(v, 'active');
    } else {
      // Stuck: every edge here is used, so this node's place in the trail is settled.
      stack.pop();
      g.markNode(u, 'done');
      if (!trail.empty()) {
        g.markEdge(trail.get(trail.size() - 1), u, 'path');
      }
      trail.append(u);
    }
  }

  if (trail.size() !== ends.length + 1) {
    t.note('The walk is over but some edges were never reached: the graph is in separate pieces, so no walk uses them all');
    return [];
  }
  return trail.toArray();
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  eulerianTrail(t.graph('g', input.graph), t);
}
