// Routing: classify each incoming request and send it to the handler that specialises in its kind. The
// classifier here is a stand-in for a model: it counts how many of the request's words are on each
// route's keyword list, picks the highest count, and falls back to a default route when no count
// reaches a threshold. Costs are illustrative.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const ROUTER = 0; // node 0 of the graph; nodes 1 .. m are the routes, and the last node is the default

/** How many of the words are keywords of a route. This is the whole of the stand-in classifier. */
function keywordScore(words: string[], keywords: string[]): number {
  let score = 0;
  for (const word of words) {
    if (keywords.includes(word)) {
      score += 1;
    }
  }
  return score;
}

/** Route every request. keywords[r] belongs to route node r + 1, costs[v] is what the handler at
 * node v charges for one request, and expected[i] is the node request i was meant for. Return the
 * node chosen for each request, and the total cost. */
function routeRequests(
  g: TracedGraph,
  scores: TracedGrid,
  t: Tracer,
  keywords: string[][],
  costs: number[],
  minScore: number,
  requests: string[],
  expected: number[],
): [number[], number] {
  const m = keywords.length;
  const fallback = m + 1;
  const handled = new Array<number>(m + 2).fill(0);
  const chosen: number[] = [];
  let cost = 0;
  let wrong = 0;
  let last = -1;
  for (let i = 0; i < requests.length; i++) {
    if (last >= 0) {
      g.markNode(last, 'visited');
    }
    const row = scores.addRow(requests[i]);
    const words = requests[i].split(/\s+/).filter((w) => w !== '');
    let best = fallback;
    let bestScore = 0;
    for (let r = 0; r < m; r++) {
      g.inspect(ROUTER, r + 1);
      const score = keywordScore(words, keywords[r]);
      scores.set(row, r, score);
      if (score > bestScore) {
        // a tie stays with the earlier route
        bestScore = score;
        best = r + 1;
      }
    }
    if (bestScore < minScore) {
      best = fallback; // too little evidence for any route
    }
    g.markEdge(ROUTER, best, 'path');
    g.markNode(best, 'active');
    scores.mark(row, best - 1, 'path');
    handled[best] += 1;
    g.setValue(best, handled[best]);
    cost += costs[best];
    t.set('cost', cost);
    if (best !== expected[i]) {
      wrong += 1;
      scores.mark(row, best - 1, 'rejected');
      t.note(`Misrouted: this request was meant for ${g.label(expected[i])}, but the count sends it to ${g.label(best)}`);
    }
    chosen.push(best);
    last = best;
  }
  let dearest = 0;
  for (let v = 1; v < m + 2; v++) {
    dearest = Math.max(dearest, costs[v]);
  }
  t.note(
    `${requests.length - wrong} of ${requests.length} requests reached the handler they were meant for. The cost is ${cost}; ` +
      `sending every request to the dearest handler would cost ${requests.length * dearest}`,
  );
  return [chosen, cost];
}

interface Input {
  graph: GraphSpec;
  requests: { text: string; expected: number }[];
  keywords: string[][];
  costs: number[];
  min_score: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Chosen route');
  t.legend('active', 'Handling');
  t.legend('visited', 'Has handled');
  t.legend('rejected', 'Misrouted');
  const g = t.graph('routes', input.graph);
  const labels: string[] = [];
  for (let v = 1; v < g.size(); v++) {
    labels.push(g.label(v));
  }
  const scores = t.table('scores', [], labels);
  const requests = input.requests.map((request) => request.text);
  const expected = input.requests.map((request) => request.expected);
  routeRequests(g, scores, t, input.keywords, input.costs, input.min_score, requests, expected);
}
