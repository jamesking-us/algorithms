// Contamination check: find benchmark items that also appear in a training corpus. Hash every run of
// n consecutive words (n-gram) of the corpus into a set; score each benchmark item by the share of its
// own n-grams found there; flag the items above a threshold; then compare the pass rate on flagged items
// with the rate on the rest. A canary string, an unlikely marker published with the benchmark, is looked
// for as well. The corpus is a handful of invented sentences, and whether an item was passed comes from a
// lookup table that stands in for a model.
import type { TracedBuckets, TracedGrid, Tracer } from '#algoviz';

const FNV_OFFSET = 2166136261;
const FNV_PRIME = 16777619;
const NGRAMS = 0; // the columns of the benchmark table
const FOUND = 1;
const SHARE = 2;
const FLAGGED = 3;
const PASSED = 4;

/** The words of a text, separated by spaces. */
function splitWords(text: string): string[] {
  const words: string[] = [];
  let i = 0;
  while (i < text.length) {
    if (text[i] === ' ') {
      i += 1;
      continue;
    }
    let j = i;
    while (j < text.length && text[j] !== ' ') {
      j += 1;
    }
    words.push(text.slice(i, j));
    i = j;
  }
  return words;
}

/** Words first .. first + n - 1 with a space between each two: the n-gram as it is shown. */
function runOfWords(words: string[], first: number, n: number): string {
  let shown = words[first];
  for (let k = first + 1; k < first + n; k++) {
    shown += ' ' + words[k];
  }
  return shown;
}

/** The 32-bit FNV-1a hash of words first .. first + n - 1 joined by spaces, less its top bit. */
function ngramKey(words: string[], first: number, n: number): number {
  let h = FNV_OFFSET;
  for (let k = first; k < first + n; k++) {
    if (k > first) {
      h = Math.imul((h ^ 32) >>> 0, FNV_PRIME) >>> 0; // the space between two words
    }
    for (let c = 0; c < words[k].length; c++) {
      h = Math.imul((h ^ words[k].charCodeAt(c)) >>> 0, FNV_PRIME) >>> 0;
    }
  }
  return h & 0x7fffffff;
}

/** The last four hexadecimal digits of a key, to show in the table. */
function short(key: number): string {
  return [12, 8, 4, 0].map((shift) => '0123456789abcdef'[(key >> shift) & 15]).join('');
}

/** Where the key is in its bucket, or -1. */
function position(seen: TracedBuckets, key: number): number {
  const bucket = key % seen.count();
  for (let i = 0; i < seen.size(bucket); i++) {
    if (seen.peekKey(bucket, i) === key) {
      return i;
    }
  }
  return -1;
}

/** Put the hash of every n-gram of every document into the set. Return how many distinct ones. */
function indexCorpus(corpus: string[], n: number, seen: TracedBuckets, t: Tracer): number {
  let stored = 0;
  for (let d = 0; d < corpus.length; d++) {
    t.set('reading', `corpus document ${d + 1}`);
    const words = splitWords(corpus[d]);
    for (let first = 0; first < words.length - n + 1; first++) {
      const key = ngramKey(words, first, n);
      if (position(seen, key) < 0) {
        t.set('n-gram', runOfWords(words, first, n));
        seen.put(key % seen.count(), key, null, short(key));
        stored += 1;
      }
    }
  }
  return stored;
}

/** Slide a window of n words along the item and look each n-gram up. Return how many n-grams the
 * item has and how many of them are in the set. */
function overlap(text: string, n: number, seen: TracedBuckets, t: Tracer): [number, number] {
  const words = splitWords(text);
  const total = words.length - n + 1;
  let found = 0;
  for (let first = 0; first < total; first++) {
    const key = ngramKey(words, first, n);
    t.set('n-gram', runOfWords(words, first, n));
    seen.probe(key % seen.count());
    const i = position(seen, key);
    if (i >= 0) {
      seen.key(key % seen.count(), i);
      found += 1;
    }
  }
  return [Math.max(total, 0), found];
}

/** The number of the first document that contains the canary string as a word, or 0. */
function findCanary(corpus: string[], canary: string): number {
  for (let d = 0; d < corpus.length; d++) {
    for (const word of splitWords(corpus[d])) {
      if (word === canary) {
        return d + 1;
      }
    }
  }
  return 0;
}

interface Item {
  text: string;
  origin: string;
  passed: number;
}

/** Score every item and flag those whose share of n-grams found is at least `threshold` percent. */
function check(items: Item[], n: number, threshold: number, seen: TracedBuckets, table: TracedGrid, t: Tracer): boolean[] {
  const flagged: boolean[] = [];
  for (let i = 0; i < items.length; i++) {
    t.set('reading', `benchmark item ${i + 1}`);
    const [total, found] = overlap(items[i].text, n, seen, t);
    table.set(i, NGRAMS, total);
    table.set(i, FOUND, found);
    const share = total > 0 ? Math.floor((100 * found) / total) : 0;
    table.set(i, SHARE, share);
    const flag = total > 0 && 100 * found >= threshold * total;
    if (flag) {
      table.setText(i, FLAGGED, 'flag');
      table.mark(i, FLAGGED, 'target');
    }
    flagged.push(flag);
  }
  return flagged;
}

interface Input {
  n: number;
  threshold: number;
  corpus: string[];
  items: Item[];
  buckets: number;
  canary: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Flagged: overlaps the corpus');
  t.legend('done', 'Passed');
  t.legend('frontier', 'The check got this item wrong');
  const n = input.n;
  const threshold = input.threshold;
  const corpus = input.corpus;
  const items = input.items;
  t.set('n', n);
  const seen = t.buckets('corpus n-grams', input.buckets);
  const stored = indexCorpus(corpus, n, seen, t);
  t.note(
    `The corpus of ${corpus.length} documents has ${stored} distinct runs of ${n} words. Only their hashes are ` +
      'kept: four digits of each are shown',
  );
  const table = t.table(
    'benchmark',
    items.map((item, i) => `item ${i + 1}, ${item.origin}`),
    ['n-grams', 'found', 'share %', 'flagged', 'passed'],
  );
  const flagged = check(items, n, threshold, seen, table, t);

  // The stand-in's results on the items the check flagged and on the ones it calls clean.
  let flaggedCount = 0;
  let flaggedPassed = 0;
  let cleanPassed = 0;
  let missed = 0;
  let falseFlags = 0;
  for (let i = 0; i < items.length; i++) {
    const passed = items[i].passed === 1;
    table.setText(i, PASSED, passed ? 'yes' : 'no');
    if (passed) {
      table.mark(i, PASSED, 'done');
    }
    if (flagged[i]) {
      flaggedCount += 1;
      flaggedPassed += passed ? 1 : 0;
    } else {
      cleanPassed += passed ? 1 : 0;
    }
    if (flagged[i] && items[i].origin === 'new') {
      falseFlags += 1;
      table.mark(i, FLAGGED, 'frontier');
    }
    if (!flagged[i] && items[i].origin !== 'new') {
      missed += 1;
      table.setText(i, FLAGGED, 'miss');
      table.mark(i, FLAGGED, 'frontier');
    }
  }
  const cleanCount = items.length - flaggedCount;
  t.set('passed, flagged items', `${flaggedPassed} of ${flaggedCount}`);
  t.set('passed, other items', `${cleanPassed} of ${cleanCount}`);
  t.set('leaked items missed', missed);
  t.set('new items flagged', falseFlags);
  if (input.canary !== '') {
    const document = findCanary(corpus, input.canary);
    t.set('canary string', document > 0 ? `in document ${document}` : 'not in the corpus');
    if (document > 0) {
      t.note(
        `The benchmark's canary string ${input.canary} is in document ${document}: the benchmark file ` +
          'itself was collected, whatever the overlap scores say',
      );
    }
  }
  if (flaggedCount === 0) {
    t.note(
      `No item shares ${threshold}% of its ${n}-word runs with the corpus. The stand-in passes ` +
        `${cleanPassed} of ${cleanCount} items`,
    );
  } else {
    t.note(
      `Flagged items: the stand-in passes ${flaggedPassed} of ${flaggedCount}. Other items: ${cleanPassed} of ` +
        `${cleanCount}. The second figure is the one to report, as far as the check can be trusted`,
    );
  }
}
