// Piece table: a document kept as a list of pieces, each a span of one of two buffers. The original
// text is never changed and typed text is only ever appended to the add buffer, so an edit changes
// the list of pieces and never moves the text.
import type { TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

const ORIGINAL = 0;
const ADD = 1;

/**
 * The document is the pieces read in order. A piece says which buffer, where in it, and how long.
 *
 * Each piece is a node in a linked list; its value is its length, and it shows the text it stands for.
 */
export class PieceTable {
  private readonly t: Tracer;
  private readonly buffers: TracedText[];
  private readonly list: TracedNodes;
  private readonly bufferOf: number[] = []; // bufferOf[node.id]: which buffer the piece is a span of
  private readonly startOf: number[] = []; // startOf[node.id]: where in that buffer it starts
  private head: TracedNode | null = null;
  private shown = -1; // the buffer in which a piece's span is highlighted, or -1

  constructor(t: Tracer, text: string) {
    this.t = t;
    this.buffers = [this.t.text('original', text), this.t.text('add buffer', '')];
    this.list = t.nodes('pieces', 'list');
    if (text.length > 0) {
      this.head = this.piece(ORIGINAL, 0, text.length);
    }
    this.list.pointer('head', this.head);
  }

  /** A new piece: `length` characters of a buffer from `start`. */
  private piece(buffer: number, start: number, length: number): TracedNode {
    const node = this.list.create(length); // drawn as its length: a span of text does not fit a node
    this.bufferOf.push(buffer);
    this.startOf.push(start);
    node.note((buffer === ORIGINAL ? 'orig ' : 'add ') + String(start));
    return node;
  }

  /** Highlight in its buffer the span a piece stands for, or no span if `node` is null. */
  private showSpan(node: TracedNode | null): void {
    const buffer = node === null ? -1 : this.bufferOf[node.id];
    if (this.shown !== -1 && this.shown !== buffer) {
      this.buffers[this.shown].range('piece', 0, -1);
    }
    if (node !== null) {
      const start = this.startOf[node.id];
      this.buffers[buffer].range('piece', start, start + node.peek() - 1);
    }
    this.shown = buffer;
  }

  /**
   * Make a piece boundary at `position` and return the pieces either side of it.
   *
   * Walk the list, skipping whole pieces. If the position falls inside a piece, replace that
   * piece by two: the characters before the position and those from it on.
   */
  private splitAt(position: number): [TracedNode | null, TracedNode | null] {
    let before: TracedNode | null = null;
    let node = this.head;
    while (node !== null) {
      this.list.pointer('cur', node);
      this.showSpan(node);
      const length = node.value;
      if (position < length) {
        break;
      }
      position -= length; // the whole piece comes before the position
      before = node;
      node = node.next;
    }
    this.list.drop('cur');
    this.showSpan(null);
    if (node === null || position === 0) {
      return [before, node];
    }
    // The position is inside this piece: split it in two.
    const buffer = this.bufferOf[node.id];
    const start = this.startOf[node.id];
    const left = this.piece(buffer, start, position);
    const right = this.piece(buffer, start + position, node.peek() - position);
    left.next = right;
    right.next = node.next;
    this.link(before, left);
    this.list.free(node);
    return [left, right];
  }

  /** Make `node` follow `before`, or be the first piece if `before` is null. */
  private link(before: TracedNode | null, node: TracedNode | null): void {
    if (before === null) {
      this.head = node;
      this.list.pointer('head', node);
    } else {
      before.next = node;
    }
  }

  /** Insert text before character `position`: append it to the add buffer and link in one new piece. */
  insert(position: number, text: string): void {
    const [before, after] = this.splitAt(position);
    const start = this.buffers[ADD].size();
    this.buffers[ADD].append(text);
    const node = this.piece(ADD, start, text.length);
    node.next = after;
    this.link(before, node);
  }

  /** Delete `count` characters from `position`: cut at both ends and unlink the pieces between. */
  delete(position: number, count: number): void {
    const [, last] = this.splitAt(position + count);
    const [before, first] = this.splitAt(position);
    this.link(before, last);
    let node = first;
    while (node !== last) {
      const following: TracedNode | null = node!.next;
      this.list.free(node!);
      node = following;
    }
  }

  /** The document, untraced: the pieces' text in order. */
  toString(): string {
    const parts: string[] = [];
    let node = this.head;
    while (node !== null) {
      const start = this.startOf[node.id];
      parts.push(this.buffers[this.bufferOf[node.id]].toString().slice(start, start + node.peek()));
      node = node.next;
    }
    return parts.join('');
  }
}

type Operation = ['insert', number, string] | ['delete', number, number];

export function run(input: { text: string; operations: Operation[] }, t: Tracer): void {
  const table = new PieceTable(t, input.text);
  t.set('document', table.toString());
  for (const operation of input.operations) {
    if (operation[0] === 'insert') {
      const [, position, text] = operation;
      t.note(`Insert "${text}" before character ${position}`);
      table.insert(position, text);
    } else {
      const [, position, count] = operation;
      t.note(`Delete ${count} characters from character ${position}`);
      table.delete(position, count);
    }
    t.set('document', table.toString());
  }
}
