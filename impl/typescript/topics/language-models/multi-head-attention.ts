// Causal multi-head attention: several attention heads read the same sentence side by side, each
// through its own query, key and value projections, so each can look for something different. The
// causal mask hides every later token from every head: a model that writes text must not see ahead.
//
// The projections are set by hand in the input so that each head's pattern is easy to name; a trained
// model learns its own, and they are rarely this tidy.
import { fmath, type TracedGrid, type Tracer } from '#algoviz';

const ATTENDED = 25; // a weight of this many percent or more is highlighted

/** A projection matrix times an embedding. */
function project(matrix: number[][], vector: number[]): number[] {
  const out: number[] = [];
  for (const row of matrix) {
    let total = 0.0;
    for (let c = 0; c < vector.length; c++) {
      total += row[c] * vector[c];
    }
    out.push(total);
  }
  return out;
}

function percent(weight: number): number {
  return Math.floor(weight * 100.0 + 0.5);
}

/** The value to two decimal places, for display. */
function rounded(value: number): number {
  return Math.floor(value * 100.0 + 0.5) / 100.0;
}

interface Head {
  name: string;
  query: number[][];
  key: number[][];
  value: number[][];
}

/** One head. Row i of `weights` says how much token i takes from each token; the result is
 * the mix of the tokens' value vectors by those weights. */
function attend(x: number[][], head: Head, causal: boolean, weights: TracedGrid): number[][] {
  const n = x.length;
  const keys = x.map((row) => project(head.key, row));
  const values = x.map((row) => project(head.value, row));
  const mixed: number[][] = [];
  for (let i = 0; i < n; i++) {
    const query = project(head.query, x[i]);
    const seen = causal ? i + 1 : n; // the causal mask: token i sees tokens 0..i only

    // Scores are dot products of the query with each visible key; a softmax turns them into weights.
    const scores: number[] = [];
    for (let j = 0; j < seen; j++) {
      let dot = 0.0;
      for (let c = 0; c < query.length; c++) {
        dot += query[c] * keys[j][c];
      }
      scores.push(dot);
    }
    let largest = scores[0];
    for (const score of scores) {
      largest = Math.max(largest, score);
    }
    const raised = scores.map((score) => fmath.exp(score - largest));
    let total = 0.0;
    for (const value of raised) {
      total += value;
    }

    const out = new Array<number>(values[0].length).fill(0.0);
    for (let j = 0; j < seen; j++) {
      const weight = raised[j] / total;
      weights.set(i, j, percent(weight));
      if (percent(weight) >= ATTENDED) {
        weights.mark(i, j, j > i ? 'frontier' : 'done');
      }
      for (let c = 0; c < out.length; c++) {
        out[c] += weight * values[j][c];
      }
    }
    for (let j = seen; j < n; j++) {
      weights.mark(i, j, 'rejected');
    }
    mixed.push(out);
  }
  return mixed;
}

interface Input {
  causal: boolean;
  tokens: string[];
  embeddings: number[][];
  heads: Head[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', `Weight of ${ATTENDED}% or more`);
  t.legend('rejected', 'Masked: a later token');
  t.legend('frontier', 'Looks at a later token');
  const tokens = input.tokens;
  const n = tokens.length;
  const x = input.embeddings; // one vector per token: its position and what kind of word it is
  const heads = input.heads;
  const causal = input.causal;
  t.set('causal mask', causal);
  const tables = heads.map((head) => t.table(head.name, tokens, tokens));
  const columns: string[] = [];
  for (let h = 0; h < heads.length; h++) {
    for (let c = 0; c < heads[h].value.length; c++) {
      columns.push(`${h + 1}.${c + 1}`);
    }
  }
  const output = t.table('output', tokens, columns);

  // Every head works alone on the same embeddings; the layer's output puts their results side by side.
  let first = 0;
  for (let h = 0; h < heads.length; h++) {
    t.set('head', heads[h].name);
    const mixed = attend(x, heads[h], causal, tables[h]);
    for (let i = 0; i < n; i++) {
      for (let c = 0; c < mixed[i].length; c++) {
        output.setReal(i, first + c, rounded(mixed[i][c]));
      }
    }
    first += heads[h].value.length;
  }
}
