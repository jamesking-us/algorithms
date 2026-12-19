// MinHash: estimate how alike two documents are from a short signature of each. For every
// hash function a signature keeps the smallest hash of the document's shingles, and two
// documents agree on it with probability equal to their Jaccard similarity.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

const PRIME = 1009; // hash values run from 0 to 1008
const NAMES = 'ABCDEFGH';

/** A distinct number for every shingle: its characters as digits in base 128. */
function shingleCode(text: string): number {
  let code = 0;
  for (const letter of text) {
    code = code * 128 + letter.codePointAt(0)!;
  }
  return code;
}

/** Hash function number `row`: (a * code + b) mod 1009, with a and b fixed by a formula. */
function hashValue(row: number, code: number): number {
  const a = (211 * (row + 1)) % PRIME;
  const b = (97 * (row + 1) + 13) % PRIME;
  return (a * code + b) % PRIME;
}

/** Every run of `width` consecutive characters, each once, in order of first appearance. */
function shingleSet(text: string, width: number): string[] {
  const found: string[] = [];
  for (let start = 0; start < text.length - width + 1; start++) {
    const shingle = text.slice(start, start + width);
    if (!found.includes(shingle)) {
      found.push(shingle);
    }
  }
  return found;
}

/** The exact Jaccard similarity of two documents' shingle sets, as [shared, together]. */
function jaccard(first: string, second: string, width: number): [number, number] {
  const a = shingleSet(first, width);
  const b = shingleSet(second, width);
  const shared = a.filter((shingle) => b.includes(shingle)).length;
  return [shared, a.length + b.length - shared];
}

/** numerator / denominator as a whole percentage, rounded half up, in integer arithmetic. */
function percent(numerator: number, denominator: number): number {
  return Math.floor((200 * numerator + denominator) / (2 * denominator));
}

/** Signatures of several documents: column d of the table is the signature of document d. */
export class MinHash {
  private readonly t: Tracer;
  private readonly width: number;
  private readonly hashes: number;
  private readonly texts: TracedText[];
  private readonly signatures: TracedGrid;

  constructor(t: Tracer, documents: string[], width: number, hashes: number) {
    this.t = t;
    this.width = width;
    this.hashes = hashes;
    this.texts = documents.map((document, d) => t.text(`document ${NAMES[d]}`, document));
    const rows = Array.from({ length: hashes }, (_, row) => `h${row + 1}`);
    const columns = documents.map((_, d) => NAMES[d]);
    this.signatures = t.table('signatures', rows, columns);
    t.legend('done', 'Agree');
    t.legend('rejected', 'Differ');
  }

  /** Fill column d: for each hash function, the smallest hash over the document's shingles. */
  sign(d: number): void {
    const text = this.texts[d];
    for (let start = 0; start < text.size() - this.width + 1; start++) {
      text.range('shingle', start, start + this.width - 1);
      const shingle = text.toString().slice(start, start + this.width);
      const hashes = Array.from({ length: this.hashes }, (_, row) => hashValue(row, shingleCode(shingle)));
      this.t.set('hashes', `"${shingle}": ` + hashes.map((h) => String(h)).join(', '));
      for (let row = 0; row < this.hashes; row++) {
        if (start === 0) {
          this.signatures.set(row, d, hashes[row]);
        } else if (hashes[row] < this.signatures.get(row, d)) {
          this.signatures.set(row, d, hashes[row]);
        }
      }
    }
    text.range('shingle', 1, 0);
  }

  /** In how many rows the two signatures agree. Marks each pair of cells. */
  compare(first: number, second: number): number {
    let agree = 0;
    for (let row = 0; row < this.hashes; row++) {
      const left = this.signatures.get(row, first);
      const right = this.signatures.get(row, second);
      const state = left === right ? 'done' : 'rejected';
      this.signatures.mark(row, first, state);
      this.signatures.mark(row, second, state);
      if (left === right) {
        agree += 1;
      }
    }
    return agree;
  }

  clearMarks(first: number, second: number): void {
    for (let row = 0; row < this.hashes; row++) {
      this.signatures.mark(row, first, 'idle');
      this.signatures.mark(row, second, 'idle');
    }
  }

  /** Column d, untraced. */
  signature(d: number): number[] {
    return Array.from({ length: this.hashes }, (_, row) => this.signatures.value(row, d));
  }
}

export function run(input: { documents: string[]; shingle: number; hashes: number }, t: Tracer): void {
  const documents = input.documents;
  const width = input.shingle;
  const hashes = input.hashes;
  const minhash = new MinHash(t, documents, width, hashes);
  for (let d = 0; d < documents.length; d++) {
    minhash.sign(d);
  }
  let previous: [number, number] | null = null;
  for (let first = 0; first < documents.length; first++) {
    for (let second = first + 1; second < documents.length; second++) {
      if (previous !== null) {
        minhash.clearMarks(previous[0], previous[1]);
      }
      const agree = minhash.compare(first, second);
      const [shared, together] = jaccard(documents[first], documents[second], width);
      const pair = `${NAMES[first]} and ${NAMES[second]}`;
      const estimate = `${agree}/${hashes} = ${percent(agree, hashes)}%`;
      const truth = `${shared}/${together} = ${percent(shared, together)}%`;
      t.set(pair, `estimate ${estimate}, true ${truth}`);
      t.note(`${pair}: the signatures agree in ${estimate} of rows; the shingle sets share ${truth}`);
      previous = [first, second];
    }
  }
}
