// Repo map: choose which files of a repository to outline for the model. Files are nodes and an
// edge runs from a file to each file it refers to. Rank the files by personalised PageRank, a walk
// along the references that keeps restarting at the files in the conversation, then take outlines in
// rank order until the token budget is full.
//
// No language model runs here. The graph and the outlines are scripted, and a token is a word.
import type { GraphSpec, TracedGraph, Tracer } from '#algoviz';

const DAMPING = 0.85; // the share of a file's rank that follows its references; the rest restarts
const TOLERANCE = 0.0001; // stop when a round changes the ranks by less than this in total
const MAX_ROUNDS = 100;
const SHOWN_ROUNDS = 2; // rounds recorded in full before the trace skips ahead
const CHAT_WEIGHT = 50.0; // extra restart weight for a file in the conversation; every file has 1 to begin with

/** Tokens of an outline, counting a token as a word. */
function countWords(text: string): number {
  return text.split(' ').filter((word) => word !== '').length;
}

/** Where the walk restarts: mostly at the conversation's files, evenly everywhere without any. */
function restartWeights(n: number, conversation: number[]): number[] {
  const weight = new Array<number>(n).fill(1.0);
  for (const f of conversation) {
    weight[f] += CHAT_WEIGHT;
  }
  let total = 0.0;
  for (let f = 0; f < n; f++) {
    total += weight[f];
  }
  return weight.map((w) => w / total);
}

/** Rank every file. The ranks are positive and add up to 1. */
function personalisedPagerank(g: TracedGraph, restart: number[], t: Tracer): number[] {
  const n = g.size();
  const links: number[][] = Array.from({ length: n }, () => []); // the files each file refers to
  for (const { u, v } of g.edges()) {
    links[u].push(v);
  }
  const rank = [...restart];
  for (let u = 0; u < n; u++) {
    g.setValue(u, rank[u]);
  }
  let rounds = 0;
  let change = 1.0;
  while (change >= TOLERANCE && rounds < MAX_ROUNDS) {
    rounds++;
    if (rounds === SHOWN_ROUNDS + 1) {
      t.note('Each round moves less than the one before. The trace skips ahead to the round where the ranks settle');
      t.pause();
    }
    let stranded = 0.0; // rank held by files that refer to nothing
    for (let u = 0; u < n; u++) {
      if (links[u].length === 0) {
        stranded += rank[u];
      }
    }
    const newRank = restart.map((r) => (1.0 - DAMPING) * r + DAMPING * stranded * r);
    for (let u = 0; u < n; u++) {
      if (links[u].length > 0) {
        const gift = (DAMPING * rank[u]) / links[u].length;
        for (const v of links[u]) {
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
  }
  t.resume();
  if (rounds > SHOWN_ROUNDS) {
    for (let u = 0; u < n; u++) {
      g.setValue(u, rank[u]);
    }
  }
  return rank;
}

/** The files from highest rank to lowest, earlier file first among equals. */
function byRank(rank: number[]): number[] {
  const order: number[] = [];
  for (let f = 0; f < rank.length; f++) {
    let at = order.length;
    while (at > 0 && rank[order[at - 1]] < rank[f]) {
      at--;
    }
    order.splice(at, 0, f);
  }
  return order;
}

interface Conversation {
  name: string;
  files: number[];
}

/** For each conversation in turn, the files whose outlines go in the map, best first. */
function buildMaps(g: TracedGraph, outlines: string[], budget: number, conversations: Conversation[], t: Tracer): number[][] {
  const n = g.size();
  const tokens = outlines.map((outline) => countWords(outline));
  const names = conversations.map((c) => c.name);
  const ranks = t.table('rank in thousandths', Array.from({ length: n }, (_, f) => g.label(f)), names);
  const repoMap = t.table('repo map', [], ['conversation', 'tokens', 'total']);
  t.set('token budget', budget);
  const maps: number[][] = [];
  for (let c = 0; c < conversations.length; c++) {
    const conversation = conversations[c];
    const files = conversation.files;
    if (c > 0) {
      for (let f = 0; f < n; f++) {
        g.markNode(f, 'idle');
      }
    }
    t.set('conversation', conversation.name);
    for (const f of files) {
      g.markNode(f, 'target');
      ranks.mark(f, c, 'target');
    }
    const rank = personalisedPagerank(g, restartWeights(n, files), t);
    for (let f = 0; f < n; f++) {
      ranks.set(f, c, Math.trunc(rank[f] * 1000.0 + 0.5));
    }

    // Take outlines in rank order until the next one does not fit.
    const chosen: number[] = [];
    let used = 0;
    for (const f of byRank(rank)) {
      if (files.includes(f)) {
        continue; // the model already has the whole file
      }
      if (used + tokens[f] > budget) {
        g.markNode(f, 'rejected');
        ranks.mark(f, c, 'rejected');
        t.note(
          `${g.label(f)} is next by rank, but its ${tokens[f]} tokens would take the map past ` +
            `the budget of ${budget}: the map is full at ${used}`,
        );
        break;
      }
      used += tokens[f];
      chosen.push(f);
      g.markNode(f, 'done');
      ranks.mark(f, c, 'done');
      const row = repoMap.addRow(outlines[f]);
      repoMap.set(row, 0, c + 1);
      repoMap.set(row, 1, tokens[f]);
      repoMap.set(row, 2, used);
    }
    t.set('map tokens', used);
    maps.push(chosen);
  }
  return maps;
}

interface Input {
  graph: GraphSpec;
  outlines: string[];
  budget: number;
  conversations: Conversation[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'In the conversation');
  t.legend('done', 'In the map');
  t.legend('rejected', 'Does not fit');
  const g = t.graph('repo', input.graph);
  buildMaps(g, input.outlines, input.budget, input.conversations, t);
}
