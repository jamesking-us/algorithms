// Agent memory: a store of short records, each with the time it was last used, an importance from 1 to
// 10 and a few keywords. A query scores every record on recency (which decays exponentially with the time
// since the record was last used), importance and relevance, recalls the k best, and marks them as used
// now. When the store is full, the record that scores lowest is evicted. Relevance is the share of the
// query's keywords a record has: a stand-in for the similarity of two embeddings.
import { fmath, type TracedGrid, type Tracer } from '#algoviz';

const LAST_USED = 0; // the columns of the table
const RECENCY = 1;
const IMPORTANCE = 2;
const RELEVANCE = 3;
const TOTAL = 4;

/** 100 for a record used just now, falling by a factor of e every `decay` time units. */
function recency(age: number, decay: number): number {
  return Math.trunc(100.0 * fmath.exp(-age / decay) + 0.5);
}

/** A stand-in for embedding similarity: the percentage of the query's keywords the record has. */
function keywordOverlap(query: string[], keywords: string[]): number {
  if (query.length === 0) {
    return 0;
  }
  let shared = 0;
  for (const word of query) {
    if (keywords.includes(word)) {
      shared += 1;
    }
  }
  return Math.floor((100 * shared) / query.length);
}

class MemoryStore {
  readonly table: TracedGrid;
  readonly t: Tracer;
  readonly weights: number[]; // of recency, importance and relevance
  readonly decay: number;
  readonly capacity: number;
  readonly texts: string[] = [];
  readonly lastUsed: number[] = [];
  readonly importance: number[] = [];
  readonly keywords: string[][] = [];
  readonly live: boolean[] = []; // false once a record has been evicted
  count = 0; // live records
  recalled: number[] = []; // the records the last query recalled

  constructor(table: TracedGrid, t: Tracer, weights: number[], decay: number, capacity: number) {
    this.table = table;
    this.t = t;
    this.weights = weights;
    this.decay = decay;
    this.capacity = capacity;
  }

  /** Fill in the three components of a record's score for this moment and query; return the total. */
  score(record: number, now: number, query: string[]): number {
    const recent = recency(now - this.lastUsed[record], this.decay);
    const relevant = keywordOverlap(query, this.keywords[record]);
    const total = this.weights[0] * recent + this.weights[1] * 10 * this.importance[record] + this.weights[2] * relevant;
    this.table.set(record, RECENCY, recent);
    this.table.set(record, RELEVANCE, relevant);
    this.table.set(record, TOTAL, total);
    return total;
  }

  /** Add a record, first evicting the lowest-scoring one if the store is full. Return the number
   * of the evicted record, or -1. */
  store(now: number, text: string, importance: number, keywords: string[]): number {
    this.clearMarks();
    let evicted = -1;
    if (this.count === this.capacity) {
      let lowest = 0;
      for (let record = 0; record < this.texts.length; record++) {
        if (!this.live[record]) {
          continue;
        }
        const total = this.score(record, now, []); // nothing is being asked: relevance counts for nothing
        if (evicted < 0 || total < lowest) {
          evicted = record;
          lowest = total;
        }
      }
      this.live[evicted] = false;
      this.count -= 1;
      for (let column = 0; column <= TOTAL; column++) {
        this.table.mark(evicted, column, 'rejected');
      }
      this.t.note(`The store is full: "${this.texts[evicted]}" has the lowest score (${lowest}) and is evicted`);
    }
    const row = this.table.addRow(text);
    this.texts.push(text);
    this.lastUsed.push(now);
    this.importance.push(importance);
    this.keywords.push(keywords);
    this.live.push(true);
    this.count += 1;
    this.table.set(row, LAST_USED, now);
    this.table.set(row, IMPORTANCE, 10 * importance);
    return evicted;
  }

  /** Score every record, return the k best (highest total first, the older record on a tie), and
   * mark them as used now. */
  recall(now: number, query: string[], k: number): number[] {
    this.clearMarks();
    const totals = new Array<number>(this.texts.length).fill(0);
    for (let record = 0; record < this.texts.length; record++) {
      if (this.live[record]) {
        totals[record] = this.score(record, now, query);
      }
    }
    const chosen: number[] = [];
    while (chosen.length < k && chosen.length < this.count) {
      let best = -1;
      for (let record = 0; record < this.texts.length; record++) {
        if (this.live[record] && !chosen.includes(record) && (best < 0 || totals[record] > totals[best])) {
          best = record;
        }
      }
      chosen.push(best);
      this.table.mark(best, TOTAL, 'done');
    }
    for (const record of chosen) {
      // recalling a memory refreshes it
      this.lastUsed[record] = now;
      this.table.set(record, LAST_USED, now);
    }
    this.recalled = chosen;
    return chosen;
  }

  clearMarks(): void {
    for (const record of this.recalled) {
      if (this.live[record]) {
        this.table.mark(record, TOTAL, 'idle');
      }
    }
    this.recalled = [];
  }
}

interface MemoryEvent {
  time: number;
  kind: string;
  text: string;
  importance: number;
  keywords: string[];
}

interface Input {
  weights: number[];
  decay: number;
  capacity: number;
  k: number;
  events: MemoryEvent[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Recalled');
  t.legend('rejected', 'Evicted');
  const table = t.table('memory', [], ['last used', 'recency', 'importance', 'relevance', 'total']);
  const weights = input.weights;
  const store = new MemoryStore(table, t, weights, input.decay, input.capacity);
  const k = input.k;
  t.set('weights', `recency x${weights[0]}, importance x${weights[1]}, relevance x${weights[2]}`);
  for (const event of input.events) {
    const now = event.time;
    t.set('time', now);
    if (event.kind === 'store') {
      store.store(now, event.text, event.importance, event.keywords);
      continue;
    }
    t.set('query', event.keywords.join(' '));
    const recalled = store.recall(now, event.keywords, k);
    const names = recalled.map((record) => `"${store.texts[record]}"`).join(', ');
    t.note(`Query "${event.text}" at time ${now} recalls: ${recalled.length > 0 ? names : 'nothing'}`);
  }
}
