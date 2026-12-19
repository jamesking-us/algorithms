// Hamming code: four data bits protected by three parity bits, so that any single flipped bit can be
// found and put right. The parity bits sit at positions 1, 2 and 4; parity bit p covers every position
// whose number has p in its binary form. The checks that fail on arrival add up to the position of the
// flipped bit. An eighth bit, the parity of all the others, tells one flipped bit from two.
import type { TracedGrid, Tracer } from '#algoviz';

const PARITY = [1, 2, 4]; // positions of the parity bits: the powers of two
const DATA = [3, 5, 6, 7]; // positions of the data bits: all the others
const OVERALL = 8; // position of the extra parity bit of the extended code
// Rows of the codeword table.
const BINARY = 0;
const SENT = 1;
const RECEIVED = 2;
const DECODED = 3;

/** The positions 1 to `last`. */
function positionsUpTo(last: number): number[] {
  const positions: number[] = [];
  for (let position = 1; position <= last; position++) {
    positions.push(position);
  }
  return positions;
}

/** One codeword on its way from sender to receiver. Positions count from 1; column c is position c + 1. */
class Hamming {
  extended: boolean;
  t: Tracer;
  length: number;
  word: TracedGrid;
  checks: TracedGrid;

  constructor(extended: boolean, t: Tracer) {
    this.extended = extended;
    this.t = t;
    this.length = extended ? 8 : 7;
    const labels = ['1 p1', '2 p2', '3 d1', '4 p4', '5 d2', '6 d3', '7 d4'];
    const checks = ['check 1', 'check 2', 'check 4'];
    if (extended) {
      labels.push('8 p8');
      checks.push('check all');
    }
    this.word = t.table('codeword', ['binary', 'sent', 'received', 'decoded'], labels);
    this.checks = t.table('checks', checks, ['fails']);
    for (let position = 1; position < 8; position++) {
      const digits = [4, 2, 1].map((p) => ((position & p) !== 0 ? '1' : '0')).join('');
      this.word.setText(BINARY, position - 1, digits);
    }
  }

  /** 1 if an odd number of the given positions hold a 1. */
  parity(row: number, positions: number[]): number {
    let odd = 0;
    for (const position of positions) {
      odd ^= this.word.get(row, position - 1);
    }
    return odd;
  }

  /** Place the data bits, then set each parity bit so that the positions it covers hold an even number of 1s. */
  encode(data: number[]): number[] {
    DATA.forEach((position, k) => {
      this.word.set(SENT, position - 1, data[k]);
    });
    for (const p of PARITY) {
      const covered = positionsUpTo(7).filter((position) => (position & p) !== 0 && position !== p);
      const bit = this.parity(SENT, covered);
      this.word.set(SENT, p - 1, bit);
    }
    if (this.extended) {
      const bit = this.parity(SENT, positionsUpTo(7));
      this.word.set(SENT, OVERALL - 1, bit);
    }
    const sent: number[] = [];
    for (let c = 0; c < this.length; c++) {
      sent.push(this.word.value(SENT, c));
    }
    return sent;
  }

  /** Copy the codeword to the receiver, flipping the bits at the given positions on the way. */
  transmit(flips: number[]): void {
    for (let c = 0; c < this.length; c++) {
      this.word.set(RECEIVED, c, this.word.value(SENT, c));
    }
    for (const position of flips) {
      this.word.set(RECEIVED, position - 1, 1 - this.word.value(RECEIVED, position - 1));
      this.word.mark(RECEIVED, position - 1, 'target');
    }
  }

  /** Run the three checks on the received word. The numbers of the checks that fail, added up. */
  syndrome(): number {
    let total = 0;
    PARITY.forEach((p, i) => {
      const covered = positionsUpTo(7).filter((position) => (position & p) !== 0);
      const fails = this.parity(RECEIVED, covered);
      this.checks.set(i, 0, fails);
      if (fails !== 0) {
        this.checks.mark(i, 0, 'target');
        total += p;
      }
    });
    this.t.set('syndrome', total);
    return total;
  }

  /** The data bits the receiver settles on, or null if it can tell that it cannot correct the word. */
  decode(): number[] | null {
    const syndrome = this.syndrome();
    let wrong = syndrome; // the position the decoder will flip back; 0 for none
    if (this.extended) {
      const odd = this.parity(RECEIVED, positionsUpTo(8));
      this.checks.set(3, 0, odd);
      if (odd !== 0) {
        this.checks.mark(3, 0, 'target');
        if (syndrome === 0) {
          wrong = OVERALL; // the three checks pass: the extra parity bit itself was hit
        }
      } else if (syndrome !== 0) {
        this.t.note(`The checks point at position ${syndrome}, but the parity of all eight bits is even: ` +
          'two bits were flipped. Detected, not corrected');
        return null;
      }
    }
    if (wrong === 0) {
      this.t.note('Every check passes: the word is accepted as it is');
    } else if (wrong === OVERALL) {
      this.t.note('Only the parity of all eight bits is odd: bit 8 itself was flipped');
    } else {
      const failed = PARITY.filter((p) => (syndrome & p) !== 0).map((p) => String(p));
      if (failed.length === 1) {
        this.t.note(`Only check ${syndrome} fails: flip bit ${syndrome} back`);
      } else {
        this.t.note(`The failing checks add up to ${failed.join(' + ')} = ${syndrome}: flip bit ${syndrome} back`);
      }
    }
    for (let c = 0; c < this.length; c++) {
      const bit = this.word.value(RECEIVED, c);
      this.word.set(DECODED, c, c === wrong - 1 ? 1 - bit : bit);
    }
    if (wrong !== 0) {
      this.word.mark(DECODED, wrong - 1, 'done');
    }
    return DATA.map((position) => this.word.value(DECODED, position - 1));
  }
}

function bits(values: number[]): string {
  return values.map((v) => String(v)).join('');
}

interface Input {
  data: number[];
  flips: number[];
  extended: boolean;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Flipped, or a failing check');
  t.legend('done', 'Corrected');
  const data = input.data;
  const flips = input.flips;
  const code = new Hamming(input.extended, t);
  t.set('data', bits(data));
  t.note('Data bits go to positions 3, 5, 6 and 7. Each parity bit makes the positions it covers hold an even number of 1s');
  code.encode(data);
  if (flips.length > 0) {
    t.note('In transit, noise flips ' + flips.map((p) => `bit ${p}`).join(' and '));
  } else {
    t.note('The word arrives as it was sent');
  }
  code.transmit(flips);
  const decoded = code.decode();
  if (decoded !== null) {
    t.set('decoded data', bits(decoded));
    if (bits(decoded) !== bits(data)) {
      t.note(`Decoded ${bits(decoded)}, but ${bits(data)} was sent: with two flips the checks point at a third bit, ` +
        'and the decoder cannot know');
    }
  }
}
