// The key-value cache: a model writes one token at a time, and every new token attends to all the
// tokens before it through their keys and values. Without a cache each step computes the keys and
// values of the whole prefix again; with it, each step computes one new row and reuses the rest.
// A request that shares only the start of an earlier one keeps the rows up to the first difference.
//
// The "model" is one attention head with hand-set weights and a made-up vocabulary: the mechanism of
// the cache is real, the text it writes means nothing.
import { fmath, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const TOKEN = 0; // the columns of both tables; the colour of a row's token cell is the row's state
const K1 = 1;
const K2 = 2;
const V1 = 3;
const V2 = 4;
const COLUMNS = ['token', 'k1', 'k2', 'v1', 'v2'];

/** A matrix times a vector. */
function times(matrix: number[][], vector: number[]): number[] {
  return matrix.map((row) => {
    let total = 0;
    for (let c = 0; c < vector.length; c++) {
      total += row[c] * vector[c];
    }
    return total;
  });
}

interface ModelSpec {
  vocabulary: string[];
  embedding: number[][];
  query: number[][];
  key: number[][];
  value: number[][];
  unembedding: number[][];
}

/** One attention head. A position's input is the sum of the embeddings up to it: a stand-in for
 * the layers below, in which every position has already taken in the tokens before it. */
class Model {
  tokens: string[];
  embedding: number[][]; // one vector per token
  query: number[][];
  key: number[][];
  value: number[][];
  unembedding: number[][]; // one vector per token

  constructor(spec: ModelSpec) {
    this.tokens = spec.vocabulary;
    this.embedding = spec.embedding;
    this.query = spec.query;
    this.key = spec.key;
    this.value = spec.value;
    this.unembedding = spec.unembedding;
  }

  /** The input vector of a position: the one before it plus this token's embedding. */
  state(before: number[] | null, token: string): number[] {
    const e = this.embedding[this.tokens.indexOf(token)];
    return before === null ? [...e] : e.map((value, c) => before[c] + value);
  }

  /** Attend from the last position over every key, mix the values and pick the best-scoring token. */
  nextToken(state: number[], keys: number[][], values: number[][]): string {
    const q = times(this.query, state);
    const scores = keys.map((k) => q[0] * k[0] + q[1] * k[1]);
    let largest = scores[0];
    for (const score of scores) {
      largest = Math.max(largest, score);
    }
    const weights = scores.map((score) => fmath.exp(score - largest));
    let total = 0.0;
    for (const w of weights) {
      total += w;
    }
    const mixed = [0.0, 0.0];
    for (let j = 0; j < values.length; j++) {
      mixed[0] += (weights[j] / total) * values[j][0];
      mixed[1] += (weights[j] / total) * values[j][1];
    }
    let best = 0;
    let bestScore = 0.0;
    for (let i = 0; i < this.tokens.length; i++) {
      const score = this.unembedding[i][0] * mixed[0] + this.unembedding[i][1] * mixed[1];
      if (i === 0 || score > bestScore) {
        best = i;
        bestScore = score;
      }
    }
    return this.tokens[best];
  }
}

/** Counts the key-value rows one way of generating computes: per step on the chart, and in all. */
class Meter {
  name: string;
  chart: TracedPlot;
  t: Tracer;
  perStep: number[] = [];
  total = 0;

  constructor(name: string, chart: TracedPlot, t: Tracer) {
    this.name = name;
    this.chart = chart;
    this.t = t;
  }

  step(rows: number): void {
    this.perStep.push(rows);
    this.total += rows;
    this.chart.add(this.name, this.perStep.length, rows);
    this.t.set('rows computed ' + this.name, this.total);
  }
}

/** Show a freshly computed key and value. */
function write(table: TracedGrid, row: number, key: number[], value: number[]): void {
  table.set(row, K1, key[0]);
  table.set(row, K2, key[1]);
  table.set(row, V1, value[0]);
  table.set(row, V2, value[1]);
}

/** Write `count` tokens after the prompt, running the model over the whole text again at every step. */
function generateUncached(model: Model, prompt: string[], count: number, table: TracedGrid | null, meter: Meter): string[] {
  const text = [...prompt];
  let marked = 0; // rows already coloured as computed: here every row is computed again at every step
  if (table !== null) {
    for (const token of text) {
      table.setText(table.addRow(String(table.rows() + 1)), TOKEN, token);
    }
  }
  for (let step = 0; step < count; step++) {
    let state: number[] | null = null;
    const keys: number[][] = [];
    const values: number[][] = [];
    for (let j = 0; j < text.length; j++) {
      state = model.state(state, text[j]);
      keys.push(times(model.key, state));
      values.push(times(model.value, state));
      if (table !== null) {
        write(table, j, keys[j], values[j]);
        if (j >= marked) {
          table.mark(j, TOKEN, 'frontier');
          marked = j + 1;
        }
      }
    }
    meter.step(text.length);
    const token = model.nextToken(state!, keys, values);
    text.push(token);
    if (table !== null) {
      table.setText(table.addRow(String(table.rows() + 1)), TOKEN, token);
    }
  }
  return text;
}

/** The keys and values of the text so far, one row per token, kept between steps and between requests. */
class KVCache {
  table: TracedGrid;
  text: string[] = []; // the tokens the rows belong to
  states: number[][] = []; // each position's input vector: what the layers below would cache
  keys: number[][] = [];
  values: number[][] = [];
  fresh: number[] = []; // the rows computed in the latest step
  filled = 0; // how many rows of the table show a key and a value

  constructor(table: TracedGrid) {
    this.table = table;
  }

  /** The rows computed in the latest step are from now on rows that are reused. */
  settle(): void {
    for (const row of this.fresh) {
      this.table.mark(row, TOKEN, 'done');
    }
    this.fresh = [];
  }

  /** Keep the rows of the longest prefix shared with the new prompt and throw the rest away: every
   * later row was computed from a token that is no longer there. Returns the number of rows kept. */
  keepPrefix(prompt: string[]): number {
    let kept = 0;
    while (kept < prompt.length && kept < this.text.length && prompt[kept] === this.text[kept]) {
      kept++;
    }
    this.settle();
    for (let row = kept; row < this.table.rows(); row++) {
      const computed = row < this.filled;
      if (computed || row >= prompt.length) {
        // a row with nothing computed that the prompt overwrites needs no mark
        this.table.mark(row, TOKEN, 'rejected');
      }
      if (computed) {
        for (const c of [K1, K2, V1, V2]) {
          this.table.clear(row, c);
        }
      }
    }
    this.filled = Math.min(this.filled, kept);
    this.text.length = Math.min(this.text.length, kept);
    this.states.length = Math.min(this.states.length, kept);
    this.keys.length = Math.min(this.keys.length, kept);
    this.values.length = Math.min(this.values.length, kept);
    return kept;
  }

  /** Put a token in the table, in a new row or in a row that was thrown away. Its key and value are not computed yet. */
  show(row: number, token: string): void {
    if (row === this.table.rows()) {
      this.table.addRow(String(row + 1));
    } else {
      this.table.mark(row, TOKEN, 'idle');
    }
    this.table.setText(row, TOKEN, token);
  }

  /** Compute the key and value of one more token. Nothing already stored is touched. */
  append(model: Model, token: string): void {
    const row = this.text.length;
    const state = model.state(row > 0 ? this.states[row - 1] : null, token);
    this.text.push(token);
    this.states.push(state);
    this.keys.push(times(model.key, state));
    this.values.push(times(model.value, state));
    write(this.table, row, this.keys[row], this.values[row]);
    this.filled = row + 1;
    this.table.mark(row, TOKEN, 'frontier');
    this.fresh.push(row);
  }
}

/** Write `count` tokens after the prompt, computing only the rows the cache does not hold. */
function generateCached(model: Model, prompt: string[], count: number, cache: KVCache, meter: Meter): string[] {
  const kept = cache.keepPrefix(prompt);
  const text = [...prompt];
  for (let row = kept; row < text.length; row++) {
    cache.show(row, text[row]);
  }
  for (let step = 0; step < count; step++) {
    cache.settle();
    let computed = 0;
    while (cache.text.length < text.length) {
      cache.append(model, text[cache.text.length]);
      computed++;
    }
    meter.step(computed);
    const token = model.nextToken(cache.states[cache.states.length - 1], cache.keys, cache.values);
    text.push(token);
    cache.show(text.length - 1, token);
  }
  return text;
}

interface Input {
  model: ModelSpec;
  show_uncached: boolean;
  requests: { prompt: string; generate: number }[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Computed in this step');
  t.legend('done', 'Reused from the cache');
  t.legend('rejected', 'Thrown away');
  const model = new Model(input.model);
  const chart = t.plot('work per step', ['without cache', 'with cache'], 'step', 'rows computed');
  const recomputed = input.show_uncached ? t.table('recomputed', [], COLUMNS) : null;
  const cache = new KVCache(t.table('cache', [], COLUMNS));
  const plain = new Meter('without cache', chart, t);
  const cached = new Meter('with cache', chart, t);
  const requests = input.requests;
  for (let r = 0; r < requests.length; r++) {
    const prompt = requests[r].prompt.split(/\s+/).filter((word) => word !== '');
    const count = requests[r].generate;
    if (requests.length > 1) {
      t.set('request', r + 1);
    }
    // Only the first request's uncached run is drawn; later ones are run just to count their work.
    const plainBefore = plain.total;
    const cachedBefore = cached.total;
    const expected = generateUncached(model, prompt, count, r === 0 ? recomputed : null, plain);
    const text = generateCached(model, prompt, count, cache, cached);
    const same = text.length === expected.length && text.every((token, i) => token === expected[i]) ? 'the same text' : 'a different text';
    t.note(
      `Request ${r + 1}: "${text.slice(prompt.length).join(' ')}" after "${prompt.join(' ')}". ` +
        `With the cache: ${same}, ${cached.total - cachedBefore} rows computed instead of ` +
        `${plain.total - plainBefore}`,
    );
  }
}
