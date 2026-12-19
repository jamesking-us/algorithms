// Arithmetic coding: narrow an interval once per symbol, in proportion to its probability; the bits name a point inside it.
//
// This is the integer coder of Witten, Neal and Cleary with 8-bit code values. Whenever the
// interval lies in one half of the code values, the leading bit of every number in it is
// known: that bit is sent and the interval is doubled, so it never gets too narrow to split.
import type { TracedGrid, TracedPlane, TracedText, Tracer } from '#algoviz';

const BITS = 8;
const WHOLE = 1 << BITS; // code values run from 0 to 255
const HALF = Math.floor(WHOLE / 2);
const QUARTER = Math.floor(WHOLE / 4);
const FROM = 0; // the rows of the model: each symbol owns the counts from..to-1 of the total
const TO = 1;
const LINE = 3.0; // heights in the picture of the number line
const SPLIT = 2.0;
const LABELS = 1.3;

/** A table of where each symbol's share of the counts starts and ends. */
function buildModel(symbols: string, counts: number[], t: Tracer): TracedGrid {
  const model = t.table('model', ['from', 'to'], [...symbols]);
  let below = 0;
  for (let column = 0; column < symbols.length; column++) {
    model.set(FROM, column, below);
    below += counts[column];
    model.set(TO, column, below);
  }
  return model;
}

/** The interval of code values low..high that every number still possible lies in, drawn on a number line. */
class Interval {
  readonly symbols: string;
  readonly model: TracedGrid;
  readonly total: number;
  private readonly t: Tracer;
  readonly line: TracedPlane;
  low = 0;
  high = WHOLE - 1;

  constructor(symbols: string, model: TracedGrid, t: Tracer) {
    this.symbols = symbols;
    this.model = model;
    this.total = model.value(TO, symbols.length - 1);
    this.t = t;
    this.line = t.plane('number line', { x_min: 0, x_max: WHOLE, y_min: 0, y_max: 4, x_label: 'code value' });
    const lines: [string, number][] = [['quarter', QUARTER], ['half', HALF], ['three quarters', HALF + QUARTER]];
    for (const [name, x] of lines) {
      this.line.path(name, [[x, 0.0], [x, 4.0]], false, 'rejected');
      this.line.add(x, 0.4, String(x));
    }
    this.low = 0;
    this.high = WHOLE - 1;
    this.reset();
  }

  /** Start again from the whole range of code values. */
  reset(): void {
    this.low = 0;
    this.high = WHOLE - 1;
    this.show();
  }

  /** Draw the interval as a bar from low to high + 1, and show its ends. */
  show(): void {
    const bar: [number, number][] = [
      [this.low, LINE - 0.2], [this.high + 1, LINE - 0.2], [this.high + 1, LINE + 0.2], [this.low, LINE + 0.2],
    ];
    this.line.path('interval', bar, true, 'active');
    this.t.set('interval', `${this.low}..${this.high}`);
  }

  /** Where the given number of counts ends within the interval, rounded down. */
  boundary(count: number): number {
    return this.low + Math.floor((this.high - this.low + 1) * count / this.total);
  }

  /** Keep the part of the interval that belongs to the symbol in the given column of the model. */
  narrow(column: number): void {
    // Show how the interval divides among the symbols, each in proportion to its count.
    const comb: [number, number][] = [[this.low, SPLIT + 0.4]];
    const labels: number[] = [];
    for (let k = 0; k < this.symbols.length; k++) {
      const left = this.boundary(this.model.value(FROM, k));
      const right = this.boundary(this.model.value(TO, k));
      comb.push([left, SPLIT], [right, SPLIT], [right, SPLIT + 0.4], [right, SPLIT]);
      labels.push(this.line.add((left + right) / 2, LABELS, this.symbols[k]));
    }
    this.line.path('split', comb);
    this.line.mark(labels[column], 'path');
    const start = this.model.get(FROM, column);
    const end = this.model.get(TO, column);
    const high = this.boundary(end) - 1;
    this.low = this.boundary(start);
    this.high = high;
    this.show();
    this.line.path('split', []);
    this.line.removeAll(labels);
  }
}

/** Narrow the interval for each symbol of the message; send a bit each time it falls in one half. */
function encode(message: TracedText, interval: Interval, bits: TracedText, t: Tracer): string {
  let pending = 0; // bits whose value is not known yet: each will be the opposite of the next bit sent

  const send = (bit: number): void => {
    bits.append(String(bit) + String(1 - bit).repeat(pending));
    if (pending > 0) {
      pending = 0;
      t.set('pending', pending);
    }
  };

  for (let i = 0; i < message.size(); i++) {
    const ch = message.get(i);
    interval.narrow(interval.symbols.indexOf(ch));
    message.mark(i, 'done');
    while (true) {
      if (interval.high < HALF) {
        send(0); // every number in the interval starts with 0
      } else if (interval.low >= HALF) {
        send(1); // every number in the interval starts with 1
        interval.low -= HALF;
        interval.high -= HALF;
      } else if (interval.low >= QUARTER && interval.high < HALF + QUARTER) {
        // Astride the middle, and narrow: the first bit is not known yet, but the
        // second will be its opposite. Zoom in on the middle half and remember that.
        pending += 1;
        t.set('pending', pending);
        interval.low -= QUARTER;
        interval.high -= QUARTER;
      } else {
        break;
      }
      interval.low = 2 * interval.low;
      interval.high = 2 * interval.high + 1;
      interval.show();
    }
  }
  // Two more bits pick a quarter that lies inside the interval, whatever bits come after them.
  pending += 1;
  send(interval.low < QUARTER ? 0 : 1);
  return bits.toString();
}

/** Follow the encoder's intervals, choosing at each step the symbol whose part contains the received value. */
function decode(bits: TracedText, interval: Interval, decoded: TracedText, t: Tracer): string {
  let position = 0; // the next bit to read; past the end, the bits are taken to be 0

  const nextBit = (): number => {
    let bit = 0;
    if (position < bits.size()) {
      bit = Number(bits.get(position));
    }
    position += 1;
    return bit;
  };

  let value = 0;
  for (let k = 0; k < BITS; k++) {
    value = 2 * value + nextBit();
  }
  const point = interval.line.add(value, LINE, 'value', 'diamond');
  const end = interval.symbols[interval.symbols.length - 1];
  while (true) {
    // Which share of the counts does the value fall in? The same rounding as the encoder's.
    const scaled = Math.floor(((value - interval.low + 1) * interval.total - 1) / (interval.high - interval.low + 1));
    t.set('scaled', scaled);
    let column = 0;
    while (interval.model.get(TO, column) <= scaled) {
      column += 1;
    }
    interval.narrow(column);
    decoded.append(interval.symbols[column]);
    if (interval.symbols[column] === end) {
      break;
    }
    while (true) {
      if (interval.high < HALF) {
        // the lower half: nothing to take away before doubling
      } else if (interval.low >= HALF) {
        interval.low -= HALF;
        interval.high -= HALF;
        value -= HALF;
      } else if (interval.low >= QUARTER && interval.high < HALF + QUARTER) {
        interval.low -= QUARTER;
        interval.high -= QUARTER;
        value -= QUARTER;
      } else {
        break;
      }
      interval.low = 2 * interval.low;
      interval.high = 2 * interval.high + 1;
      value = 2 * value + nextBit();
      interval.show();
      interval.line.move(point, value, LINE);
    }
  }
  t.set('scaled', null);
  t.note(`${end} marks the end of the message: the decoder stops`);
  return decoded.toString();
}

interface Input {
  symbols: string; // the last one marks the end of the message
  counts: number[];
  message: string;
}

export function run(input: Input, t: Tracer): void {
  const symbols = input.symbols;
  t.legend('done', 'Encoded');
  t.legend('path', 'Chosen symbol');
  const model = buildModel(symbols, input.counts, t);
  const message = t.text('message', input.message);
  const bits = t.text('bits', '');
  const interval = new Interval(symbols, model, t);
  encode(message, interval, bits, t);
  t.note(`${message.size()} symbols became ${bits.size()} bits`);
  interval.reset();
  const decoded = t.text('decoded', '');
  decode(bits, interval, decoded, t);
}
