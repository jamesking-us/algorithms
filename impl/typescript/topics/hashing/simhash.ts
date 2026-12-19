// SimHash: a short fingerprint of a document in which similar documents get fingerprints that
// differ in few bits. Every word votes on every bit, by its hash and its weight, and the sign of
// each total is the bit.
import type { TracedGrid, TracedText, Tracer } from '#algoviz';

const NAMES = 'ABCDEFGH';

/** A number computed from every letter of the word. */
function hashOf(word: string): number {
  let h = 0;
  for (const letter of word) {
    h = (h * 31 + letter.codePointAt(0)!) & 0x7fffffff; // keep 31 bits: the same in every language
  }
  return h;
}

/**
 * The word's hash cut to `bits` bits: the top bits after multiplying by a constant to mix the letters.
 * `Math.imul` multiplies modulo 2^32 and `>>> 0` reads the product as unsigned.
 */
export function wordHash(word: string, bits: number): number {
  const mixed = Math.imul(hashOf(word), 2654435761) >>> 0;
  return mixed >>> (32 - bits);
}

/** x written in `width` binary digits. */
function binary(x: number, width: number): string {
  let digits = '';
  for (let k = width - 1; k >= 0; k--) {
    digits += ((x >> k) & 1) === 1 ? '1' : '0';
  }
  return digits;
}

/** Each different word of the document, where it first appears, and how often it appears: its weight. */
function features(document: string): [string, number, number][] {
  const found: [string, number, number][] = [];
  let start = 0;
  for (const word of document.split(' ')) {
    if (word !== '') {
      let seen = false;
      for (let k = 0; k < found.length; k++) {
        if (found[k][0] === word) {
          found[k] = [word, found[k][1], found[k][2] + 1];
          seen = true;
        }
      }
      if (!seen) {
        found.push([word, start, 1]);
      }
    }
    start += word.length + 1;
  }
  return found;
}

/**
 * Fingerprints of several documents. Each has two rows in the table: the running total
 * for every bit, and the fingerprint read off from the signs. Column c is bit bits - 1 - c,
 * so a row reads like the binary number.
 */
export class SimHash {
  private readonly t: Tracer;
  private readonly bits: number;
  private readonly texts: TracedText[];
  private readonly table: TracedGrid;

  constructor(t: Tracer, documents: string[], bits: number) {
    this.t = t;
    this.bits = bits;
    this.texts = documents.map((document, d) => t.text(`document ${NAMES[d]}`, document));
    const rows: string[] = [];
    for (let d = 0; d < documents.length; d++) {
      rows.push(`${NAMES[d]} totals`);
      rows.push(NAMES[d]);
    }
    const columns: string[] = [];
    for (let bit = bits - 1; bit >= 0; bit--) {
      columns.push(String(bit));
    }
    this.table = t.table('bits', rows, columns);
    t.legend('rejected', 'Differ');
  }

  /** Add up the words' votes on every bit, then keep the bits whose total is positive. */
  fingerprint(d: number): number {
    const text = this.texts[d];
    const totals = 2 * d;
    let first = true;
    for (const [word, start, weight] of features(text.toString())) {
      text.range('word', start, start + word.length - 1);
      const h = wordHash(word, this.bits);
      this.t.set('hash', `${word}: ${binary(h, this.bits)}, weight ${weight}`);
      for (let c = 0; c < this.bits; c++) {
        const vote = ((h >> (this.bits - 1 - c)) & 1) === 1 ? weight : -weight;
        if (first) {
          this.table.set(totals, c, vote);
        } else {
          this.table.set(totals, c, this.table.value(totals, c) + vote);
        }
      }
      first = false;
    }
    text.range('word', 1, 0);
    this.t.set('hash', null);
    let fingerprint = 0;
    for (let c = 0; c < this.bits; c++) {
      const bit = this.table.value(totals, c) > 0 ? 1 : 0;
      this.table.set(totals + 1, c, bit);
      fingerprint = fingerprint * 2 + bit;
    }
    this.t.set(`${NAMES[d]}`, binary(fingerprint, this.bits));
    return fingerprint;
  }

  /** The Hamming distance: in how many bits the two fingerprints differ. Marks those bits. */
  distance(first: number, second: number): number {
    let differ = 0;
    for (let c = 0; c < this.bits; c++) {
      const a = this.table.get(2 * first + 1, c);
      const b = this.table.get(2 * second + 1, c);
      if (a !== b) {
        this.table.mark(2 * first + 1, c, 'rejected');
        this.table.mark(2 * second + 1, c, 'rejected');
        differ += 1;
      }
    }
    return differ;
  }

  clearMarks(first: number, second: number): void {
    for (let c = 0; c < this.bits; c++) {
      if (this.table.value(2 * first + 1, c) !== this.table.value(2 * second + 1, c)) {
        this.table.mark(2 * first + 1, c, 'idle');
        this.table.mark(2 * second + 1, c, 'idle');
      }
    }
  }
}

export function run(input: { documents: string[]; bits: number }, t: Tracer): void {
  const documents = input.documents;
  const bits = input.bits;
  const simhash = new SimHash(t, documents, bits);
  for (let d = 0; d < documents.length; d++) {
    simhash.fingerprint(d);
  }
  let previous: [number, number] | null = null;
  for (let first = 0; first < documents.length; first++) {
    for (let second = first + 1; second < documents.length; second++) {
      if (previous !== null) {
        simhash.clearMarks(previous[0], previous[1]);
      }
      const differ = simhash.distance(first, second);
      const pair = `${NAMES[first]} and ${NAMES[second]}`;
      t.set(pair, `${differ} of ${bits} bits differ`);
      t.note(`${pair}: the fingerprints differ in ${differ} of ${bits} bits`);
      previous = [first, second];
    }
  }
}
