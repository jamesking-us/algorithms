// Compressed posting lists: the sorted ids of the documents that contain a word, stored as the
// gaps between them, and those gaps written with variable-byte or Elias-gamma codes. Two lists are
// intersected by merging, or by galloping through the long one when the other is short. Last, the
// first list is split into blocks of 2^b ids and each block stored the cheaper way, as a sorted
// array of offsets or as a bitmap, as Roaring bitmaps do.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

const ID = 0; // the rows of a posting list's table
const GAP = 1;
const VBYTE = 2;
const GAMMA = 3;
const KIND = 0; // the first columns of the containers table; offsets or bitmap bits follow
const BITS = 1;
const WINDOW = 24; // the stream shows only its last bits, so that a long list stays readable

/** Variable-byte: seven bits of the number per byte, the eighth says whether another byte follows. */
function vbyteBits(gap: number): number {
  let size = 8;
  while (gap >= 128) {
    gap = Math.floor(gap / 128);
    size += 8;
  }
  return size;
}

/** Elias gamma: the number in binary, after as many 0s as it has digits after the first. */
function gammaCode(gap: number): string {
  let digits = '';
  while (gap > 0) {
    digits = String(gap % 2) + digits;
    gap = Math.floor(gap / 2);
  }
  return '0'.repeat(digits.length - 1) + digits;
}

/** A table with the ids in its first row; the gaps and their code sizes are filled in by `encode`. */
function postingTable(word: string, ids: number[], t: Tracer): TracedGrid {
  const empty = (): null[] => new Array<null>(ids.length).fill(null);
  return t.grid(word, {
    values: [[...ids], empty(), empty(), empty()],
    row_labels: ['id', 'gap', 'vbyte bits', 'gamma bits'],
    col_labels: ids.map((_, i) => String(i)),
  });
}

/** Write each id as its gap from the one before, and size the gap in both codes. */
function encode(word: string, table: TracedGrid, stream: TracedText, t: Tracer): void {
  stream.clear();
  let previous = 0;
  let vbyte = 0;
  let gamma = 0;
  for (let i = 0; i < table.cols(); i++) {
    const doc = table.get(ID, i);
    const gap = doc - previous;
    previous = doc;
    table.set(GAP, i, gap);
    table.set(VBYTE, i, vbyteBits(gap));
    const code = gammaCode(gap);
    table.set(GAMMA, i, code.length);
    const overflow = Math.min(stream.size(), stream.size() + code.length - WINDOW);
    if (overflow > 0) {
      stream.remove(0, overflow); // the oldest bits scroll off the front
    }
    stream.append(code);
    vbyte += vbyteBits(gap);
    gamma += code.length;
  }
  t.note(
    `${word}: ${table.cols()} ids take ${32 * table.cols()} bits as 32-bit numbers, ` +
      `${vbyte} as variable bytes, ${gamma} in Elias gamma`,
  );
}

/** Walk both lists together, always advancing the one with the smaller id. */
function merge(a: TracedGrid, b: TracedGrid, t: Tracer): number[] {
  const found: number[] = [];
  let comparisons = 0;
  let i = 0;
  let j = 0;
  while (i < a.cols() && j < b.cols()) {
    const x = a.get(ID, i);
    const y = b.get(ID, j);
    comparisons += 1;
    t.set('comparisons', comparisons);
    if (x === y) {
      a.mark(ID, i, 'target');
      b.mark(ID, j, 'target');
      found.push(x);
      i += 1;
      j += 1;
    } else if (x < y) {
      i += 1;
    } else {
      j += 1;
    }
  }
  t.note(`Merging: ${comparisons} comparisons, at most one per id of the two lists`);
  return found;
}

/** For each id of the short list, look ahead in the long one 1, 2, 4, 8 ... places, then binary search. */
function gallop(long: TracedGrid, short: TracedGrid, t: Tracer): number[] {
  const found: number[] = [];
  let probes = 0;
  let lo = 0; // everything in the long list before lo is smaller than the ids still to find
  const n = long.cols();
  for (let j = 0; j < short.cols(); j++) {
    const y = short.get(ID, j);
    let below = lo - 1; // the last position known to hold an id smaller than y
    let step = 1;
    let high = n; // the first position known to hold an id of at least y, or n
    while (lo + step - 1 < n) {
      const probe = lo + step - 1;
      probes += 1;
      long.mark(ID, probe, 'visited');
      if (long.get(ID, probe) >= y) {
        high = probe;
        break;
      }
      below = probe;
      step *= 2;
    }
    let left = below + 1;
    let right = high;
    while (left < right) {
      const middle = Math.floor((left + right) / 2);
      probes += 1;
      long.mark(ID, middle, 'visited');
      if (long.get(ID, middle) >= y) {
        right = middle;
      } else {
        left = middle + 1;
      }
    }
    t.set('probes', probes);
    if (left < n && long.value(ID, left) === y) {
      long.mark(ID, left, 'target');
      found.push(y);
      lo = left + 1;
    } else {
      lo = left;
    }
  }
  t.note(`Galloping: ${probes} probes of the long list`);
  return found;
}

/** Split the ids into blocks of 2^b and store each block as an array of offsets or as a bitmap. */
function containers(word: string, table: TracedGrid, blockBits: number, t: Tracer): void {
  const size = 1 << blockBits;
  const columns = ['kind', 'bits', ...Array.from({ length: size }, (_, offset) => String(offset))];
  const store = t.table(`${word} containers`, [], columns);
  let total = 0;
  let i = 0;
  while (i < table.cols()) {
    const block = Math.floor(table.value(ID, i) / size);
    const members: number[] = [];
    while (i < table.cols() && Math.floor(table.value(ID, i) / size) === block) {
      members.push(table.value(ID, i) % size);
      i += 1;
    }
    const row = store.addRow(`${block * size}-${block * size + size - 1}`);
    // An array costs b bits per id, a bitmap one bit per possible id: take the smaller.
    if (members.length * blockBits <= size) {
      store.setText(row, KIND, 'array');
      store.set(row, BITS, members.length * blockBits);
      for (let k = 0; k < members.length; k++) {
        store.set(row, BITS + 1 + k, members[k]);
      }
      total += members.length * blockBits;
    } else {
      store.setText(row, KIND, 'bitmap');
      store.set(row, BITS, size);
      for (const offset of members) {
        store.set(row, BITS + 1 + offset, 1);
      }
      total += size;
    }
  }
  t.note(`${store.rows()} containers hold the ${table.cols()} ids of ${word} in ${total} bits`);
}

interface PostingList {
  word: string;
  ids: number[];
}

export function run(input: { lists: [PostingList, PostingList]; block_bits: number }, t: Tracer): void {
  t.legend('target', 'In both');
  t.legend('visited', 'Probed');
  const [first, second] = input.lists;
  const a = postingTable(first.word, first.ids, t);
  const b = postingTable(second.word, second.ids, t);
  const stream = t.text('gamma stream', '');
  encode(first.word, a, stream, t);
  encode(second.word, b, stream, t);
  const found = merge(a, b, t);
  const [long, short] = a.cols() >= b.cols() ? [a, b] : [b, a];
  const again = gallop(long, short, t);
  if (again.length !== found.length || again.some((doc, k) => doc !== found[k])) {
    throw new Error('galloping and merging disagree');
  }
  t.set('in both', found.length > 0 ? found.map((doc) => String(doc)).join(', ') : 'none');
  containers(first.word, a, input.block_bits, t);
}
