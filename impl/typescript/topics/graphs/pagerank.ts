// PageRank: a page is important if important pages link to it. Repeat the sharing-out until the ranks settle.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

const DAMPING = 0.85; // the share of a page's rank that follows its links; the rest is spread over all pages
const TOLERANCE = 0.001; // stop when a round changes the ranks by less than this in total
const MAX_ROUNDS = 100;

/** Return the rank of every page. The ranks are positive and add up to 1. */
export function pagerank(g: TracedGraph, t: Tracer): number[] {
  const n = g.size();
  const links: number[][] = Array.from({ length: n }, () => []); // the pages each page links to
  for (const { u, v } of g.edges()) {
    links[u].push(v);
  }
  for (let u = 0; u < n; u++) {
    if (links[u].length === 0) {
      t.note(`${g.label(u)} links to nothing. Its rank is shared among all pages, as if it linked to every one`);
    }
  }

  const rank = new Array<number>(n).fill(1.0 / n);
  for (let u = 0; u < n; u++) {
    g.setValue(u, rank[u]);
  }
  const chart = t.plot('change', ['total change'], 'round', 'total change');
  t.set('tolerance', TOLERANCE);
  let rounds = 0;
  let change = 1.0;
  while (change >= TOLERANCE && rounds < MAX_ROUNDS) {
    rounds += 1;
    t.set('round', rounds);
    let stranded = 0.0; // rank held by pages with no links
    for (let u = 0; u < n; u++) {
      if (links[u].length === 0) {
        stranded += rank[u];
      }
    }
    // Every page starts the round with the same small amount, whoever links to it.
    const share = (1.0 - DAMPING) / n + (DAMPING * stranded) / n;
    const newRank = new Array<number>(n).fill(share);
    for (let u = 0; u < n; u++) {
      if (links[u].length > 0) {
        const gift = (DAMPING * rank[u]) / links[u].length;
        for (const v of links[u]) {
          if (rounds === 1) {
            g.inspect(u, v);
          }
          newRank[v] += gift;
        }
      }
    }

    change = 0.0;
    for (let u = 0; u < n; u++) {
      change += Math.abs(newRank[u] - rank[u]);
      rank[u] = newRank[u];
      g.setValue(u, rank[u]);
    }
    chart.add('total change', rounds, change);
  }

  if (change < TOLERANCE) {
    t.note(`The last round moved less than the tolerance in total: the ranks have settled after ${rounds} rounds`);
  }
  return rank;
}

export function run(input: { graph: GraphSpec }, t: Tracer): void {
  pagerank(t.graph('g', input.graph), t);
}
