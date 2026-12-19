// Gap buffer: the text of an editor in one array with a gap of free slots at the cursor. Typing
// fills the gap, deleting widens it, and moving the cursor carries characters across it.
import type { TracedBuckets, Tracer } from '#algoviz';

/** The character code of a one-character string, as Python's `ord`. */
function ord(ch: string): number {
  return ch.codePointAt(0)!;
}

/** The one-character string of a character code, as Python's `chr`. */
function chr(code: number): string {
  return String.fromCodePoint(code);
}

/**
 * Characters in slots[0..gapStart-1] come before the cursor, those in slots[gapEnd..] after it.
 *
 * The slots between are the gap, free for typing. Each slot holds one character, stored as its
 * character code and shown as the character.
 */
export class GapBuffer {
  private readonly t: Tracer;
  private readonly slots: TracedBuckets;
  private gapStart: number; // the cursor: the first free slot
  private gapEnd: number; // one past the last free slot

  constructor(t: Tracer, capacity: number, text: string) {
    this.t = t;
    this.slots = t.buckets('buffer', capacity);
    const chars = [...text];
    this.gapStart = chars.length;
    this.gapEnd = capacity;
    for (let i = 0; i < chars.length; i++) {
      this.slots.put(i, ord(chars[i]), null, chars[i]);
    }
    for (let i = this.gapStart; i < this.gapEnd; i++) {
      this.slots.mark(i, 'frontier');
    }
    this.show();
  }

  /** Type one character at the cursor: it fills the first slot of the gap. */
  insert(ch: string): void {
    if (this.gapStart === this.gapEnd) {
      this.grow();
    }
    this.slots.put(this.gapStart, ord(ch), null, ch);
    this.slots.mark(this.gapStart, 'idle');
    this.gapStart += 1;
  }

  /** Delete the character before the cursor: its slot joins the gap. Nothing is moved. */
  backspace(): void {
    if (this.gapStart === 0) {
      return;
    }
    this.gapStart -= 1;
    this.slots.remove(this.gapStart, 0);
    this.slots.mark(this.gapStart, 'frontier');
  }

  /** Put the cursor before character `position`, carrying each character it passes across the gap. */
  moveTo(position: number): void {
    while (this.gapStart > position) {
      // Left: the character before the gap moves to the far end of the gap.
      this.gapStart -= 1;
      this.gapEnd -= 1;
      const code = this.slots.peekKey(this.gapStart, 0);
      this.slots.remove(this.gapStart, 0);
      this.slots.put(this.gapEnd, code, null, chr(code));
      this.slots.mark(this.gapEnd, 'idle');
      this.slots.mark(this.gapStart, 'frontier');
    }
    while (this.gapStart < position) {
      // Right: the character after the gap moves to its near end.
      const code = this.slots.peekKey(this.gapEnd, 0);
      this.slots.remove(this.gapEnd, 0);
      this.slots.put(this.gapStart, code, null, chr(code));
      this.slots.mark(this.gapStart, 'idle');
      this.slots.mark(this.gapEnd, 'frontier');
      this.gapStart += 1;
      this.gapEnd += 1;
    }
  }

  /** The gap is used up: move to an array twice the size, with the new gap at the cursor. */
  grow(): void {
    let capacity = this.slots.count();
    const before: number[] = [];
    for (let i = 0; i < this.gapStart; i++) {
      before.push(this.slots.peekKey(i, 0));
    }
    const after: number[] = [];
    for (let i = this.gapEnd; i < capacity; i++) {
      after.push(this.slots.peekKey(i, 0));
    }
    this.t.note(`The gap is used up: copy the text into ${2 * capacity} slots`);
    capacity *= 2;
    this.slots.resize(capacity);
    for (let i = 0; i < before.length; i++) {
      this.slots.put(i, before[i], null, chr(before[i]));
    }
    this.gapEnd = capacity - after.length;
    for (let i = 0; i < after.length; i++) {
      this.slots.put(this.gapEnd + i, after[i], null, chr(after[i]));
    }
    for (let i = this.gapStart; i < this.gapEnd; i++) {
      this.slots.mark(i, 'frontier');
    }
  }

  /** The number of characters in the text. */
  length(): number {
    return this.slots.count() - (this.gapEnd - this.gapStart);
  }

  /** The text, untraced. */
  toString(): string {
    const codes: number[] = [];
    for (let i = 0; i < this.gapStart; i++) {
      codes.push(this.slots.peekKey(i, 0));
    }
    for (let i = this.gapEnd; i < this.slots.count(); i++) {
      codes.push(this.slots.peekKey(i, 0));
    }
    return codes.map(chr).join('');
  }

  /** Show the text with a bar at the cursor, and where the gap is. */
  show(): void {
    const text = [...this.toString()];
    this.t.set('text', text.slice(0, this.gapStart).join('') + '|' + text.slice(this.gapStart).join(''));
    this.t.set('gap', this.gapStart < this.gapEnd ? `${this.gapStart}..${this.gapEnd - 1}` : 'none');
  }
}

type Operation = ['insert', string] | ['backspace' | 'move', number];

export function run(input: { capacity: number; text: string; operations: Operation[] }, t: Tracer): void {
  t.legend('frontier', 'Gap');
  const buffer = new GapBuffer(t, input.capacity, input.text);
  for (const operation of input.operations) {
    if (operation[0] === 'insert') {
      for (const ch of operation[1]) {
        buffer.insert(ch);
      }
    } else if (operation[0] === 'backspace') {
      for (let k = 0; k < operation[1]; k++) {
        buffer.backspace();
      }
    } else if (operation[0] === 'move') {
      buffer.moveTo(Math.min(operation[1], buffer.length()));
    }
    buffer.show();
  }
}
