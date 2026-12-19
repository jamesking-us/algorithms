// Reciprocal rank fusion: merge a keyword ranking and a semantic ranking of the same documents.
// Every list that returned a document gives it 1 / (k + its rank there); the sums decide the final order.
// Only ranks are used, so the two searches' scores need not be on the same scale.
import type { TracedGrid, Tracer } from '#algoviz';

const SOURCES = ['keyword', 'semantic'] as const;
const SCORE = [0, 2]; // the column of each search's own score
const RANK = [1, 3]; // the column of the document's rank in each search
const FUSED = 4;
const FINAL = 5;
const SHOWN = 1000.0; // the table shows fused scores times 1000: a cell has room for three digits

/** The documents with a positive score, best first. Equal scores keep their original order. */
function ranking(scores: number[]): number[] {
  const order: number[] = [];
  for (let d = 0; d < scores.length; d++) {
    if (scores[d] > 0.0) {
      let place = order.length;
      while (place > 0 && scores[d] > scores[order[place - 1]]) {
        place--;
      }
      order.splice(place, 0, d);
    }
  }
  return order;
}

/** Each document's fused score: the sum of 1 / (k + rank) over the lists it appears in. */
function fuse(table: TracedGrid, rankings: number[][], k: number, documents: number): number[] {
  const fused = new Array<number>(documents).fill(0.0);
  for (let source = 0; source < rankings.length; source++) {
    for (let position = 0; position < rankings[source].length; position++) {
      const d = rankings[source][position];
      const rank = position + 1;
      table.set(d, RANK[source], rank);
      fused[d] += 1.0 / (k + rank);
      table.setReal(d, FUSED, SHOWN * fused[d]);
    }
  }
  return fused;
}

function placeName(rank: number): string {
  return rank === 0 ? 'not returned' : `rank ${rank}`;
}

interface Input {
  documents: string[];
  keyword: number[];
  semantic: number[];
  k: number;
}

export function run(input: Input, t: Tracer): void {
  const names = input.documents;
  const count = names.length;
  const k = input.k;
  const table = t.table('fusion', names, ['keyword score', 'keyword rank', 'semantic score', 'semantic rank', 'fused x 1000', 'final rank']);
  t.legend('path', 'Winner');
  t.set('k', input.k);

  // What each search reports. A score of 0 means that search did not return the document.
  const scores = SOURCES.map((source) => [...input[source]]);
  for (let source = 0; source < SOURCES.length; source++) {
    for (let d = 0; d < count; d++) {
      if (scores[source][d] > 0.0) {
        table.setReal(d, SCORE[source], scores[source][d]);
      } else {
        table.setText(d, SCORE[source], '-');
      }
    }
  }

  const rankings = scores.map((list) => ranking(list));
  const fused = fuse(table, rankings, k, count);
  const final = ranking(fused);
  for (let position = 0; position < final.length; position++) {
    table.set(final[position], FINAL, position + 1);
  }
  if (final.length > 0) {
    const winner = final[0];
    table.mark(winner, FUSED, 'path');
    table.mark(winner, FINAL, 'path');
    const places = SOURCES.map((_, source) => table.value(winner, RANK[source]));
    t.note(`${names[winner]} wins: keyword ${placeName(places[0])}, semantic ${placeName(places[1])}`);
  }
}
