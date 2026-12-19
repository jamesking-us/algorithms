// Burrows-Wheeler transform: sort the rotations of a text and keep the last column; undo it with the LF mapping.
import type { TracedGrid, TracedNode, TracedText, Tracer } from '#algoviz';

const SENTINEL = '$'; // ends the text; sorts before every letter and occurs nowhere else
const COUNT = 0; // the rows of the table of counts
const NEXT = 1;

/**
 * Does the rotation that starts at a sort before the one that starts at b?
 *
 * The two are compared character by character, wrapping around the end of the text.
 * The sentinel occurs once, so two different rotations always differ somewhere.
 */
function rotationLess(text: TracedText, a: number, b: number): boolean {
  const n = text.size();
  for (let k = 0; k < n; k++) {
    if (!text.equal((a + k) % n, text, (b + k) % n)) {
      return text.peek((a + k) % n) < text.peek((b + k) % n);
    }
  }
  return false;
}

/** The start of every rotation, in sorted order of the rotations: an insertion sort. */
function sortRotations(text: TracedText, t: Tracer): TracedGrid {
  const n = text.size();
  const order = t.table('order', ['start'], Array.from({ length: n }, (_, j) => String(j)));
  for (let j = 0; j < n; j++) {
    order.set(0, j, j);
  }
  for (let i = 1; i < n; i++) {
    const start = order.get(0, i);
    let j = i - 1;
    while (j >= 0) {
      const other = order.get(0, j);
      if (!rotationLess(text, start, other)) {
        break;
      }
      order.set(0, j + 1, other); // the larger rotation moves one place right
      j -= 1;
    }
    order.set(0, j + 1, start);
  }
  return order;
}

/** Write out the sorted rotations, one row each, and read their last characters. */
function transform(text: TracedText, order: TracedGrid, t: Tracer): TracedText {
  const n = text.size();
  const s = text.toString();
  const rows: TracedText[] = [];
  for (let j = 0; j < n; j++) {
    const start = order.get(0, j);
    const row = t.text(`row ${j}`, s.slice(start) + s.slice(0, start));
    row.align(text, 0);
    rows.push(row);
  }
  const last = t.text('last', '');
  for (let j = 0; j < n; j++) {
    const ch = rows[j].get(n - 1);
    rows[j].mark(n - 1, 'done');
    last.append(ch);
  }
  return last;
}

/**
 * LF[j] is the row whose rotation is row j's rotation turned one step right.
 *
 * That rotation starts with row j's last character. Rows that start with the same
 * character keep the order of the rows they come from, so LF[j] is where that
 * character's block of rows starts, plus the number of the same character above
 * row j in the last column: a counting sort of the last column.
 */
function lfMapping(last: TracedText, t: Tracer): TracedGrid {
  const n = last.size();
  const alphabet = [...new Set(last.toString())].sort((a, b) => (a < b ? -1 : a > b ? 1 : 0));
  const counts = t.table('counts', ['count', 'next'], alphabet);
  for (let j = 0; j < n; j++) {
    const column = alphabet.indexOf(last.get(j));
    counts.set(COUNT, column, counts.value(COUNT, column) + 1);
  }
  let above = 0; // rows that start with a smaller character
  for (let column = 0; column < alphabet.length; column++) {
    counts.set(NEXT, column, above);
    above += counts.get(COUNT, column);
  }
  const lf = t.table('lf', ['LF'], Array.from({ length: n }, (_, j) => String(j)));
  for (let j = 0; j < n; j++) {
    const column = alphabet.indexOf(last.get(j));
    const row = counts.get(NEXT, column);
    lf.set(0, j, row);
    counts.set(NEXT, column, row + 1);
  }
  return lf;
}

/**
 * Rebuild the text from its last character backwards.
 *
 * Row 0 starts with the sentinel, so its last character is the last letter of the text.
 * LF leads to the row that starts with that letter, whose last character comes before it.
 */
function inverse(last: TracedText, lf: TracedGrid, t: Tracer): string {
  const n = last.size();
  const decoded = t.nodes('decoded', 'list');
  let head: TracedNode | null = null;
  let row = 0;
  for (let k = 0; k < n - 1; k++) {
    last.pointer('row', row);
    const ch = last.get(row);
    const node = decoded.create(ch.charCodeAt(0), ch);
    if (head !== null) {
      node.next = head; // each character goes in front of those after it
    }
    head = node;
    row = lf.get(0, row);
  }
  last.pointer('row', -1);
  return spelled(head);
}

/** The characters of a list, untraced. */
function spelled(head: TracedNode | null): string {
  let out = '';
  while (head !== null) {
    out += String.fromCharCode(head.peek());
    head = head.next;
  }
  return out;
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Last column');
  const text = t.text('text', input.text);
  text.append(SENTINEL);
  const order = sortRotations(text, t);
  const last = transform(text, order, t);
  t.note(`The transform is ${last.toString()}: only this is stored`);
  const lf = lfMapping(last, t);
  const decoded = inverse(last, lf, t);
  t.note(`Following LF from row 0 spelled the text from its end: ${decoded}`);
}
