// Apriori: find the sets of items often bought together, one size at a time, and the rules they imply.
//
// The support of an itemset is the number of transactions that contain all of it. Every subset of a frequent
// itemset is frequent too, so the candidates of size k + 1 are built only by joining frequent itemsets of size
// k, and a candidate is dropped without counting if any of its subsets of size k is infrequent. The surviving
// candidates are counted in one pass over the transactions. From each frequent itemset I, a rule A -> I - A
// is reported when its confidence, support(I) / support(A), is high enough.
import type { TracedBuckets, TracedGrid, Tracer } from '#algoviz';

/** The items are short codes (one letter each in the examples), written side by side: MBJ. */
function nameOf(itemset: number[], items: string[]): string {
  return itemset.map((i) => items[i]).join('');
}

/** Whether two itemsets hold the same items in the same order. */
function sameSet(a: number[], b: number[]): boolean {
  return a.length === b.length && a.every((item, i) => item === b[i]);
}

/** The position of an itemset in a list of itemsets, compared by value, or -1. */
function indexOfSet(sets: number[][], itemset: number[]): number {
  return sets.findIndex((s) => sameSet(s, itemset));
}

/** Whether a transaction holds every item of the set; stops at the first item missing. */
function contains(transactions: TracedGrid, row: number, itemset: number[]): boolean {
  for (const item of itemset) {
    if (transactions.get(row, item) === 0) {
      return false;
    }
  }
  return true;
}

/** Join two frequent itemsets of size k that agree on all but their last item into one of size k + 1. */
function candidatesFrom(frequent: number[][]): number[][] {
  const joined: number[][] = [];
  for (let a = 0; a < frequent.length; a++) {
    for (let b = a + 1; b < frequent.length; b++) {
      if (sameSet(frequent[a].slice(0, -1), frequent[b].slice(0, -1))) {
        joined.push([...frequent[a], frequent[b][frequent[b].length - 1]]);
      }
    }
  }
  return joined;
}

/** The Apriori test: drop one item at a time; every such subset must have been frequent. */
function hasInfrequentSubset(candidate: number[], frequent: number[][]): boolean {
  for (let skip = 0; skip < candidate.length; skip++) {
    const subset = [...candidate.slice(0, skip), ...candidate.slice(skip + 1)];
    if (indexOfSet(frequent, subset) < 0) {
      return true;
    }
  }
  return false;
}

/** Find every itemset bought together in at least minSupport transactions, with its support.
 *
 * Bucket k - 1 collects the frequent itemsets of size k; the last bucket collects the rejected candidates. */
function apriori(
  transactions: TracedGrid,
  itemsets: TracedBuckets,
  t: Tracer,
  items: string[],
  minSupport: number,
): [number[][], number[]] {
  const rejected = itemsets.count() - 1;
  let key = 0; // every candidate gets its own key; the bucket shows its label instead
  const found: number[][] = [];
  const supports: number[] = [];
  let candidates: number[][] = items.map((_, i) => [i]);
  let previous: number[][] = []; // the frequent itemsets one item smaller than the candidates
  let size = 1;
  while (candidates.length > 0) {
    t.set('size', size);
    const frequent: number[][] = [];
    for (const candidate of candidates) {
      const label = nameOf(candidate, items);
      if (size > 1 && hasInfrequentSubset(candidate, previous)) {
        itemsets.put(rejected, key, null, label); // never counted
        key += 1;
        continue;
      }
      const bucket = size - 1;
      itemsets.put(bucket, key, 0, label);
      const slot = itemsets.size(bucket) - 1;
      let support = 0;
      for (let row = 0; row < transactions.rows(); row++) {
        if (contains(transactions, row, candidate)) {
          support += 1;
          itemsets.setValue(bucket, slot, support);
        }
      }
      if (support >= minSupport) {
        frequent.push(candidate);
        supports.push(support);
      } else {
        itemsets.remove(bucket, slot);
        itemsets.put(rejected, key, support, label);
      }
      key += 1;
    }
    found.push(...frequent);
    previous = frequent;
    size += 1;
    if (size > rejected) {
      break; // no transaction is longer than this: no bigger itemset can be frequent
    }
    candidates = candidatesFrom(frequent);
  }
  return [found, supports];
}

/** Every rule A -> B with A and B disjoint, A + B frequent and confidence (in whole percent) high enough. */
function rules(
  found: number[][],
  supports: number[],
  items: string[],
  minConfidence: number,
  board: TracedBuckets,
): [number[], number[], number][] {
  const out: [number[], number[], number][] = [];
  for (let f = 0; f < found.length; f++) {
    const itemset = found[f];
    if (itemset.length < 2) {
      continue;
    }
    for (let mask = 1; mask < (1 << itemset.length) - 1; mask++) {
      const given = itemset.filter((_, i) => (mask & (1 << i)) !== 0);
      const then = itemset.filter((_, i) => (mask & (1 << i)) === 0);
      const confidence = Math.floor((supports[f] * 100) / supports[indexOfSet(found, given)]);
      if (confidence >= minConfidence) {
        board.put(0, out.length, confidence, nameOf(given, items) + '->' + nameOf(then, items));
        out.push([given, then, confidence]);
      }
    }
  }
  return out;
}

interface Input {
  items: string[];
  transactions: string[][];
  min_support: number;
  min_confidence: number;
}

export function run(input: Input, t: Tracer): void {
  const items = input.items;
  const baskets = input.transactions;
  const values = baskets.map((basket) => items.map((item) => (basket.includes(item) ? 1 : null)));
  const transactions = t.grid('transactions', {
    values,
    row_labels: baskets.map((_, r) => `T${r + 1}`),
    col_labels: items,
  });
  const longest = Math.max(1, Math.max(...baskets.map((basket) => basket.length)));
  const labels: string[] = [];
  for (let k = 1; k <= longest; k++) {
    labels.push(`size ${k}`);
  }
  labels.push('rejected');
  const itemsets = t.buckets('itemsets', labels.length, labels);
  const board = t.buckets('rules', 1, ['confidence %']);
  t.set('min support', input.min_support);
  const [found, supports] = apriori(transactions, itemsets, t, items, input.min_support);
  t.set('min confidence %', input.min_confidence);
  rules(found, supports, items, input.min_confidence, board);
}
