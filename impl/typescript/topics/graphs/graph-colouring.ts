// Graph colouring: give each node the smallest colour no neighbour has, and see how much the order matters.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

/**
 * Colour the nodes one at a time in the given order. Colours are numbered from 1.
 *
 * Returns the colour of each node. `name` labels the order on screen.
 */
function greedyColouring(g: TracedGraph, t: Tracer, order: number[], name: string): number[] {
  const colour = new Array<number>(g.size()).fill(0); // 0: not coloured yet
  let used = 0;
  // takenBy[c] === u means a neighbour of u has colour c. One list serves every node without being cleared.
  const takenBy = new Array<number>(g.size() + 2).fill(-1);
  const coloured = t.list(name, 'g');
  for (const u of order) {
    g.markNode(u, 'active');
    for (const v of g.neighbors(u)) {
      takenBy[colour[v]] = u;
    }
    let c = 1;
    while (takenBy[c] === u) {
      c += 1;
    }
    colour[u] = c;
    g.setValue(u, c);
    g.markNode(u, 'done');
    coloured.append(u);
    if (c > used) {
      used = c;
      t.set(`colours, ${name}`, used);
    }
  }
  return colour;
}

/** The nodes sorted by how many neighbours they have, most first. Ties keep their numbering. */
function largestDegreeFirst(g: TracedGraph): number[] {
  const degree = new Array<number>(g.size()).fill(0);
  for (const { u, v } of g.edges()) {
    degree[u] += 1;
    degree[v] += 1;
  }
  return Array.from({ length: g.size() }, (_, u) => u).sort((a, b) => degree[b] - degree[a]);
}

export function run(input: { graph: GraphSpec; order: number[] }, t: Tracer): void {
  const g = t.graph('g', input.graph);
  greedyColouring(g, t, input.order, 'given order');

  t.note('The same graph again, this time colouring the nodes with the most neighbours first');
  for (let u = 0; u < g.size(); u++) {
    g.setValue(u, null);
    g.markNode(u, 'idle');
  }
  greedyColouring(g, t, largestDegreeFirst(g), 'degree order');
}
