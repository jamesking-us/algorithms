// Self-attention: every token scores every other token, turns the scores into weights with a softmax, and takes the weighted mix of their values.
import { fmath, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

const SCALE = 0.5; // 1 / √d for vectors of d = 4 numbers, so that scores do not grow with the length of the vectors

function markRow(table: TracedGrid, row: number, state: string): void {
  for (let c = 0; c < table.cols(); c++) {
    table.mark(row, c, state);
  }
}

/**
 * Fill `output` row by row: row i is the mix of the value rows, weighted by how well query i matches each key.
 *
 * With `causal` a token may only look at itself and the tokens before it, as in a model that writes text.
 */
function attention(
  queries: TracedGrid,
  keys: TracedGrid,
  values: TracedGrid,
  scores: TracedGrid,
  weights: TracedGrid,
  output: TracedGrid,
  t: Tracer,
  causal: boolean,
): void {
  const n = queries.rows();
  const d = queries.cols();
  for (let i = 0; i < n; i++) {
    markRow(queries, i, 'active');
    const seen = causal ? i + 1 : n;

    // Scores: the dot product of query i with every key, scaled by 1/√d.
    for (let j = 0; j < n; j++) {
      if (j >= seen) {
        scores.mark(i, j, 'rejected'); // a later token: masked out
        weights.mark(i, j, 'rejected');
        continue;
      }
      let dot = 0.0;
      for (let c = 0; c < d; c++) {
        dot += queries.realValue(i, c) * keys.realValue(j, c);
      }
      scores.setReal(i, j, dot * SCALE);
    }

    // Softmax along the row. Subtracting the largest score first keeps exp from overflowing
    // and changes nothing else: the common factor cancels when the row is divided by its sum.
    let largest = scores.realValue(i, 0);
    for (let j = 1; j < seen; j++) {
      largest = Math.max(largest, scores.realValue(i, j));
    }
    t.set('largest score', largest);
    let total = 0.0;
    for (let j = 0; j < seen; j++) {
      const raised = fmath.exp(scores.getReal(i, j) - largest);
      weights.setReal(i, j, raised);
      total += raised;
    }
    t.set('row sum', total);
    for (let j = 0; j < seen; j++) {
      weights.setReal(i, j, weights.realValue(i, j) / total);
    }

    // The output for token i: each value row times its weight, added up.
    for (let c = 0; c < d; c++) {
      let mixed = 0.0;
      for (let j = 0; j < seen; j++) {
        mixed += weights.realValue(i, j) * values.realValue(j, c);
      }
      output.setReal(i, c, mixed);
    }
    markRow(queries, i, 'idle');
  }
  t.set('largest score', null);
  t.set('row sum', null);
}

interface Input {
  queries: GridSpec & { row_labels: string[] };
  keys: GridSpec;
  values: GridSpec & { col_labels: string[] };
  causal: boolean;
}

export function run(input: Input, t: Tracer): void {
  const queries = t.grid('queries', input.queries);
  const keys = t.grid('keys', input.keys);
  const values = t.grid('values', input.values);
  const tokens = input.queries.row_labels;
  const scores = t.table('scores', tokens, tokens);
  const weights = t.table('weights', tokens, tokens);
  const output = t.table('output', tokens, input.values.col_labels);
  t.set('causal', input.causal);
  attention(queries, keys, values, scores, weights, output, t, input.causal);
}
