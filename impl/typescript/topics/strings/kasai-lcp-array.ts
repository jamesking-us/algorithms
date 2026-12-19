// Kasai's algorithm: the LCP array of a text from its suffix array in O(n), carrying the shared length from one suffix to the next.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

const SA = 0; // the rows of the table of sorted suffixes: one column for each place in the order
const LCP = 1;

/** The suffix array, by plain comparison of the suffixes: the input to Kasai's algorithm, not part of it. */
function sortedSuffixes(s: string): number[] {
  return Array.from({ length: s.length }, (_, i) => i).sort((a, b) => {
    const x = s.slice(a);
    const y = s.slice(b);
    return x < y ? -1 : x > y ? 1 : 0;
  });
}

/**
 * Fill row `lcp` of `order`: entry k is how many leading characters the suffix in place k
 * shares with the suffix in place k - 1, its neighbour in sorted order. Entry 0 is 0.
 *
 * The suffixes are taken in the order of the text, so that each is the one before with its first
 * character removed, and the shared length h carries over less one.
 */
function lcpArray(text: TracedText, order: TracedGrid, rank: TracedGrid, t: Tracer): number[] {
  const n = text.size();
  const s = text.toString();
  const suffix = t.text('suffix', s); // the suffix at i, whose first character is cut off as i moves on
  const neighbour = t.text('neighbour', ''); // the suffix just before it in sorted order
  neighbour.align(suffix, 0);
  order.set(LCP, 0, 0); // the first suffix has nothing before it
  let h = 0;
  t.set('h', h);
  let shown = 0; // how many characters the range "first h" covers
  for (let i = 0; i < n; i++) {
    if (i > 0) {
      suffix.remove(0); // the h - 1 characters still marked are still shared, with the new neighbour too
    }
    text.pointer('i', i);
    const k = rank.get(0, i);
    let j = -1;
    if (k === 0) {
      h = 0; // the smallest suffix has no neighbour (h is already 0: a larger h would put a suffix before it)
      text.pointer('j', j);
      neighbour.clear();
    } else {
      j = order.get(SA, k - 1);
      text.pointer('j', j);
      neighbour.splice(0, neighbour.size(), s.slice(j));
    }
    if (h > 0 || shown > 0) {
      neighbour.range('first h', 0, h - 1); // known to be shared before any comparison
      shown = h;
    }
    if (k === 0) {
      continue;
    }
    while (i + h < n && j + h < n && suffix.equal(h, neighbour, h)) {
      suffix.mark(h, 'done');
      h += 1;
    }
    order.set(LCP, k, h);
    if (h > 0) {
      h -= 1; // the next suffix keeps all but the first of these characters
    }
    t.set('h', h);
  }
  text.pointer('i', -1);
  text.pointer('j', -1);
  if (shown > 0) {
    neighbour.range('first h', 0, -1);
  }
  return Array.from({ length: n }, (_, k) => order.value(LCP, k));
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Shared');
  const s = input.text;
  const n = s.length;
  const text = t.text('text', s);
  const order = t.table('sorted', ['sa', 'lcp'], Array.from({ length: n }, (_, k) => String(k)));
  const rank = t.table('rank', ['rank'], [...s]);

  // The suffix array is given; its inverse, rank, says where each suffix stands in the order.
  t.note('The suffix array lists the suffixes in sorted order; rank is its inverse');
  const sa = sortedSuffixes(s);
  for (let k = 0; k < n; k++) {
    order.set(SA, k, sa[k]);
  }
  for (let k = 0; k < n; k++) {
    const i = order.get(SA, k);
    rank.set(0, i, k);
  }

  const lcp = lcpArray(text, order, rank, t);

  // Every substring is the beginning of a suffix; lcp[k] of those beginnings were already counted with the suffix before.
  const total = Math.floor(n * (n + 1) / 2);
  const repeated = lcp.reduce((sum, x) => sum + x, 0);
  t.set('distinct substrings', total - repeated);
  t.note(`${total} substrings counted at every place they start, less the ${repeated} that lcp says ` +
    `the suffix before already began with: ${total - repeated} distinct`);
}
