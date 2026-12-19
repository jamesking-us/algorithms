// A quotient filter: a compact table of hash fingerprints that answers "was this word added?"
// with "definitely not" or "probably yes". Each fingerprint is split into a quotient, which picks
// a slot, and a remainder, which is stored; three bits per slot say where each remainder belongs.
import type { TracedGrid, Tracer } from '#algoviz';

const OCCUPIED = 0; // the rows of the table
const CONTINUATION = 1;
const SHIFTED = 2;
const REMAINDER = 3;

/** A number computed from every letter of the word. */
function hashOf(word: string): number {
  let h = 0;
  for (const letter of word) {
    h = (h * 31 + letter.codePointAt(0)!) & 0x7fffffff; // keep 31 bits: the same in every language
  }
  return h;
}

/**
 * The top `bits` bits of the word's hash, multiplied by a constant to mix the letters together.
 * `Math.imul` multiplies modulo 2^32 and `>>> 0` reads the product as unsigned.
 */
export function fingerprintOf(word: string, bits: number): number {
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

/**
 * A set of words kept as fingerprints of q + r bits in 2^q slots.
 *
 * The top q bits of a fingerprint, its quotient, name its home slot; the slot stores only
 * the low r bits, its remainder. Remainders with the same quotient sit together in a run, runs
 * sit in order of quotient, and a run is pushed right when the slots it wants are taken. In each
 * slot, `occupied` says some fingerprint has this slot as its home, `continuation` that the
 * remainder here is not the first of its run, and `shifted` that it is not in its home slot.
 */
export class QuotientFilter {
  private readonly t: Tracer;
  private readonly q: number;
  private readonly r: number;
  private readonly size: number;
  private readonly slots: TracedGrid;
  private count = 0;
  private marked: number[] = []; // cells the last operation marked, as row * size + slot
  private walked = false; // whether the last operation showed where a cluster and a run start

  constructor(t: Tracer, quotientBits: number, remainderBits: number) {
    this.t = t;
    this.q = quotientBits;
    this.r = remainderBits;
    this.size = 1 << quotientBits;
    const rows = ['occupied', 'continuation', 'shifted', 'remainder'];
    this.slots = t.table('slots', rows, Array.from({ length: this.size }, (_, slot) => String(slot)));
    t.legend('target', 'Home slot');
    t.legend('path', 'Run');
    t.legend('done', 'Match');
  }

  /** The word's quotient and remainder, shown in binary. */
  split(word: string): [number, number] {
    const fingerprint = fingerprintOf(word, this.q + this.r);
    const quotient = fingerprint >> this.r;
    const remainder = fingerprint & ((1 << this.r) - 1);
    this.t.set(
      'fingerprint',
      `${word}: ${binary(quotient, this.q)} ${binary(remainder, this.r)}, ` +
        `quotient ${quotient}, remainder ${remainder}`,
    );
    return [quotient, remainder];
  }

  private bit(row: number, slot: number): boolean {
    return this.slots.get(row, slot) === 1;
  }

  /** Set or clear one bit, writing only if it changes. A clear bit is shown empty. */
  private writeBit(row: number, slot: number, bit: boolean): void {
    if (bit && this.slots.value(row, slot) === 0) {
      this.slots.set(row, slot, 1);
    } else if (!bit && this.slots.value(row, slot) === 1) {
      this.slots.clear(row, slot);
    }
  }

  /** A slot holds no remainder exactly when all three of its bits are clear. */
  private isEmpty(slot: number): boolean {
    return !this.bit(OCCUPIED, slot) && !this.bit(CONTINUATION, slot) && !this.bit(SHIFTED, slot);
  }

  private next(slot: number): number {
    return (slot + 1) % this.size;
  }

  /**
   * The slot where the run of `quotient` starts, or would start. Its occupied bit must be set.
   *
   * Walk back to the start of the cluster, the nearest slot whose remainder is not shifted.
   * From there, runs come in order of quotient: skip one run for each occupied slot passed
   * on the way forward to the home slot.
   */
  private runStart(quotient: number): number {
    let b = quotient;
    while (this.bit(SHIFTED, b)) {
      b = (b + this.size - 1) % this.size;
    }
    this.t.set('cluster start', b);
    let s = b;
    while (b !== quotient) {
      s = this.next(s); // skip the rest of the run that starts at s
      while (this.bit(CONTINUATION, s)) {
        s = this.next(s);
      }
      b = this.next(b); // and go on to the next home slot that has a run
      while (!this.bit(OCCUPIED, b)) {
        b = this.next(b);
      }
    }
    this.t.set('run start', s);
    this.walked = true;
    return s;
  }

  /** false means the word was never added. true means it probably was. */
  mightContain(word: string): boolean {
    this.clearMarks();
    const [quotient, remainder] = this.split(word);
    this.mark(OCCUPIED, quotient, 'target');
    if (!this.bit(OCCUPIED, quotient)) {
      this.t.note(`${word}: definitely not added, because no fingerprint has slot ${quotient} as its home`);
      return false;
    }
    let s = this.runStart(quotient);
    while (true) {
      this.mark(REMAINDER, s, 'path');
      if (this.slots.get(REMAINDER, s) === remainder) {
        this.mark(REMAINDER, s, 'done');
        this.t.note(`${word}: probably added, because its run holds remainder ${remainder}`);
        return true;
      }
      s = this.next(s);
      if (!this.bit(CONTINUATION, s)) {
        break;
      }
    }
    this.t.note(`${word}: definitely not added, because its run has no remainder ${remainder}`);
    return false;
  }

  /** Store the word's fingerprint. Returns false if it is already there or no slot is free. */
  add(word: string): boolean {
    this.clearMarks();
    const [quotient, remainder] = this.split(word);
    this.mark(OCCUPIED, quotient, 'target');
    if (this.count === this.size) {
      this.t.note('Every slot is taken: the filter is full');
      return false;
    }
    if (this.isEmpty(quotient)) {
      this.slots.set(REMAINDER, quotient, remainder);
      this.writeBit(OCCUPIED, quotient, true);
      this.count += 1;
      this.t.note(`Slot ${quotient} is empty: the remainder goes straight into its home`);
      return true;
    }
    const hasRun = this.bit(OCCUPIED, quotient);
    this.writeBit(OCCUPIED, quotient, true); // set first, so the walk below stops at this slot
    let s = this.runStart(quotient);
    if (hasRun) {
      this.t.note(`Slot ${quotient} already has a run, starting at slot ${s}: the remainder joins its end`);
      // Look along the run for the remainder, and add it after the run's last remainder.
      while (true) {
        this.mark(REMAINDER, s, 'path');
        if (this.slots.get(REMAINDER, s) === remainder) {
          this.t.note(`Remainder ${remainder} is already in the run: nothing to add`);
          return false;
        }
        s = this.next(s);
        if (!this.bit(CONTINUATION, s)) {
          break;
        }
      }
    } else {
      this.t.note(`Slot ${quotient} gets a new run, at slot ${s}: after the runs of the home slots before it`);
    }
    this.insertAt(s, remainder, hasRun, s !== quotient);
    this.count += 1;
    return true;
  }

  /** Put a remainder in slot s, first moving everything from s up to the next empty slot one to the right. */
  private insertAt(s: number, remainder: number, continuation: boolean, shifted: boolean): void {
    let e = s;
    while (!this.isEmpty(e)) {
      e = this.next(e);
    }
    const last = (e + this.size - 1) % this.size;
    if (last === s) {
      this.t.note(`Make room: move the remainder in slot ${s} one slot right`);
    } else if (e !== s) {
      this.t.note(`Make room: move the remainders in slots ${s} to ${last} one slot right`);
    }
    let j = e;
    while (j !== s) {
      const i = (j + this.size - 1) % this.size;
      const moved = this.slots.get(REMAINDER, i);
      this.slots.set(REMAINDER, j, moved);
      this.writeBit(CONTINUATION, j, this.slots.value(CONTINUATION, i) === 1);
      this.writeBit(SHIFTED, j, true); // one slot further from its home than before
      j = i;
    }
    this.slots.set(REMAINDER, s, remainder);
    this.writeBit(CONTINUATION, s, continuation);
    this.writeBit(SHIFTED, s, shifted);
  }

  private mark(row: number, slot: number, state: string): void {
    this.slots.mark(row, slot, state);
    const cell = row * this.size + slot;
    if (!this.marked.includes(cell)) {
      this.marked.push(cell);
    }
  }

  /** Clear what the last operation marked and showed. */
  private clearMarks(): void {
    for (const cell of this.marked) {
      this.slots.mark(Math.floor(cell / this.size), cell % this.size, 'idle');
    }
    this.marked = [];
    if (this.walked) {
      this.t.set('cluster start', null);
      this.t.set('run start', null);
      this.walked = false;
    }
  }

  /** Every stored fingerprint, quotient and remainder joined again, in slot order from a cluster start. Untraced. */
  fingerprints(): number[] {
    const found: number[] = [];
    let start = 0;
    while (start < this.size && this.slots.value(SHIFTED, start) === 1) {
      start += 1;
    }
    if (this.count === 0 || start === this.size) {
      return found;
    }
    let quotient = -1;
    for (let k = 0; k < this.size; k++) {
      const slot = (start + k) % this.size;
      const filled =
        this.slots.value(OCCUPIED, slot) + this.slots.value(CONTINUATION, slot) + this.slots.value(SHIFTED, slot) > 0;
      if (!filled) {
        continue;
      }
      if (this.slots.value(CONTINUATION, slot) === 0) { // a new run: the next home slot with a run
        quotient = quotient !== -1 ? (quotient + 1) % this.size : slot;
        while (this.slots.value(OCCUPIED, quotient) === 0) {
          quotient = (quotient + 1) % this.size;
        }
      }
      found.push((quotient << this.r) | this.slots.value(REMAINDER, slot));
    }
    return found;
  }
}

interface Input {
  quotient_bits: number;
  remainder_bits: number;
  operations: [string, string][];
}

export function run(input: Input, t: Tracer): void {
  const words = new QuotientFilter(t, input.quotient_bits, input.remainder_bits);
  const added: string[] = [];
  const width = input.quotient_bits + input.remainder_bits;
  for (const [name, word] of input.operations) {
    if (name === 'add') {
      words.add(word);
      added.push(word);
    } else if (name === 'query') {
      if (words.mightContain(word) && !added.includes(word)) {
        const twin = added.find((other) => fingerprintOf(other, width) === fingerprintOf(word, width))!;
        t.note(`A false positive: ${word} was never added, but ${twin} has the same fingerprint`);
      }
    }
  }
}
