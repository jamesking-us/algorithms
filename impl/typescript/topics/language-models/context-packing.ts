// Packing a context window: each retrieved chunk costs tokens and has a relevance score, and the
// prompt has a token budget. Three ways to choose: take chunks by score, take them by score per token,
// or find the best set exactly with the 0/1 knapsack recurrence. The first two are quick and can be
// wrong; the third is always right and costs a table.
//
// The chunks, their token counts and their scores are made up: no retriever or model runs here.
import type { TracedArray, TracedGrid, Tracer } from '#algoviz';

const TOKENS = 0; // the columns of the chunks table
const SCORE = 1;
const PER_100 = 2;
const BY_SCORE = 3;
const BY_DENSITY = 4;
const OPTIMAL = 5;
const USED = 0; // the columns of the results table
const TOTAL = 1;

type Chunk = [number, number]; // tokens, score

/** The chunks from best to worst: by score, or by score per token. Equal ones stay in input order. */
function ranked(chunks: Chunk[], byDensity: boolean): number[] {
  const order: number[] = [];
  for (let i = 0; i < chunks.length; i++) {
    let at = order.length;
    while (at > 0 && better(chunks[i], chunks[order[at - 1]], byDensity)) {
      at--;
    }
    order.splice(at, 0, i);
  }
  return order;
}

/** Is chunk a strictly better than chunk b? Densities are compared by cross-multiplying, with no division. */
function better(a: Chunk, b: Chunk, byDensity: boolean): boolean {
  if (byDensity) {
    return a[1] * b[0] > b[1] * a[0];
  }
  return a[1] > b[1];
}

/** Go down the ranking and take every chunk that still fits. */
function greedy(chunks: Chunk[], budget: number, byDensity: boolean, column: number, table: TracedGrid, t: Tracer): number[] {
  const chosen: number[] = [];
  let left = budget;
  for (const i of ranked(chunks, byDensity)) {
    t.set('budget left', left);
    if (table.get(i, TOKENS) <= left) {
      left -= chunks[i][0];
      chosen.push(i);
      table.setText(i, column, 'in');
      table.mark(i, column, 'done');
    } else {
      table.setText(i, column, 'out');
      table.mark(i, column, 'rejected');
    }
  }
  t.set('budget left', left);
  return chosen;
}

/** The largest number of tokens that divides every cost and the budget: the table needs one column per unit. */
function unitOf(chunks: Chunk[], budget: number): number {
  let unit = budget;
  for (const [tokens] of chunks) {
    let a = unit;
    let b = tokens;
    while (b !== 0) {
      [a, b] = [b, a % b];
    }
    unit = a;
  }
  return unit;
}

/** The best set exactly. best[c] is the highest score reachable with c units of budget and the
 * chunks seen so far; a chunk either leaves best[c] alone or improves it to best[c - cost] + score. */
function optimal(chunks: Chunk[], budget: number, unit: number, best: TracedArray, table: TracedGrid): number[] {
  const capacity = Math.floor(budget / unit);
  const took = chunks.map(() => new Array<boolean>(capacity + 1).fill(false));
  for (let i = 0; i < chunks.length; i++) {
    const cost = Math.floor(chunks[i][0] / unit);
    table.mark(i, TOKENS, 'active');
    for (let c = capacity; c > cost - 1; c--) {
      // downwards, so that a chunk is not used twice
      const withChunk = best.peek(c - cost) + chunks[i][1];
      if (withChunk > best.peek(c)) {
        best.set(c, withChunk);
        took[i][c] = true;
      }
    }
    table.mark(i, TOKENS, 'idle');
  }

  // Walk back from the full budget to read off which chunks the best score used.
  const chosen: number[] = [];
  let c = capacity;
  for (let i = chunks.length - 1; i > -1; i--) {
    if (took[i][c]) {
      chosen.push(i);
      c -= Math.floor(chunks[i][0] / unit);
      table.setText(i, OPTIMAL, 'in');
      table.mark(i, OPTIMAL, 'done');
    } else {
      table.setText(i, OPTIMAL, 'out');
      table.mark(i, OPTIMAL, 'rejected');
    }
  }
  chosen.reverse();
  return chosen;
}

/** Write a policy's tokens used and total score into the results table. Returns the score. */
function report(results: TracedGrid, row: number, chunks: Chunk[], chosen: number[]): number {
  let used = 0;
  let score = 0;
  for (const i of chosen) {
    used += chunks[i][0];
    score += chunks[i][1];
  }
  results.set(row, USED, used);
  results.set(row, TOTAL, score);
  return score;
}

interface Input {
  budget: number;
  chunks: [string, number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'In the prompt');
  t.legend('rejected', 'Left out');
  t.legend('target', 'The best score possible');
  t.legend('frontier', 'Below the best');
  const names = input.chunks.map((chunk) => chunk[0]);
  const chunks: Chunk[] = input.chunks.map((chunk) => [chunk[1], chunk[2]]);
  const budget = input.budget;
  const table = t.table('chunks', names, ['tokens', 'score', 'per 100', 'by score', 'by density', 'optimal']);
  for (let i = 0; i < chunks.length; i++) {
    table.set(i, TOKENS, chunks[i][0]);
    table.set(i, SCORE, chunks[i][1]);
    table.set(i, PER_100, Math.floor((chunks[i][1] * 100) / chunks[i][0]));
  }
  const results = t.table('results', ['greedy by score', 'greedy by density', 'optimal'], ['tokens used', 'score']);
  t.set('budget', budget);

  const byScore = report(results, 0, chunks, greedy(chunks, budget, false, BY_SCORE, table, t));
  const byDensity = report(results, 1, chunks, greedy(chunks, budget, true, BY_DENSITY, table, t));
  t.set('budget left', null);

  const unit = unitOf(chunks, budget);
  const best = t.array('best score by budget', new Array<number>(Math.floor(budget / unit) + 1).fill(0));
  t.note(`The exact answer: one bar per ${unit} tokens of budget, raised chunk by chunk`);
  const bestScore = report(results, 2, chunks, optimal(chunks, budget, unit, best, table));

  results.mark(0, TOTAL, byScore === bestScore ? 'target' : 'frontier');
  results.mark(1, TOTAL, byDensity === bestScore ? 'target' : 'frontier');
  results.mark(2, TOTAL, 'target');
  const missed: string[] = [];
  for (const [name, score] of [['by score', byScore], ['by density', byDensity]] as const) {
    if (score < bestScore) {
      missed.push(name);
    }
  }
  if (missed.length === 0) {
    t.note(`Both greedy rules find the best score, ${bestScore}`);
  } else {
    t.note(`The best score is ${bestScore}. Greedy ${missed.join(' and greedy ')} missed it`);
  }
}
