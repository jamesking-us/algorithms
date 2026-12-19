// A rope: a long string kept as a binary tree of short pieces, so that joining two strings,
// cutting one in two, inserting and deleting move a few links instead of copying the text.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * A string as a tree. A leaf holds a piece of the text; its value is the piece's length.
 *
 * Every other node has two children, and its value is its weight: the number of characters
 * under its left child. The tree is not rebalanced.
 */
export class Rope {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly text: string[] = []; // text[id] is the piece held by leaf number id
  private root: TracedNode | null;

  constructor(t: Tracer, pieces: string[]) {
    this.t = t;
    this.nodes = t.nodes('rope', 'tree');
    this.root = this.build(pieces, 0, pieces.length);
    this.nodes.pointer('root', this.root);
  }

  /** A new leaf holding a piece of text. */
  private leaf(piece: string): TracedNode {
    const node = this.nodes.create(piece.length, piece);
    while (this.text.length <= node.id) {
      this.text.push('');
    }
    this.text[node.id] = piece;
    return node;
  }

  /** A balanced tree over pieces[lo:hi], or null if there are none. */
  private build(pieces: string[], lo: number, hi: number): TracedNode | null {
    if (lo === hi) {
      return null;
    }
    if (hi - lo === 1) {
      return this.leaf(pieces[lo]);
    }
    const mid = Math.floor((lo + hi) / 2);
    const left = this.build(pieces, lo, mid);
    const right = this.build(pieces, mid, hi);
    const weight = this.length(left);
    const node = this.nodes.create(weight);
    node.left = left;
    node.right = right;
    return node;
  }

  /** How many characters are under a node: its own value plus those of the nodes down its right side. */
  private length(node: TracedNode | null): number {
    let total = 0;
    while (node !== null) {
      total += node.value; // a weight counts the left subtree, so only the right one is still to add
      node = node.right;
    }
    return total;
  }

  /** The character at position i, counting from 0. The position must exist. */
  index(i: number): string {
    let node = this.root!;
    this.t.set('i', i);
    this.nodes.pointer('cur', node);
    while (node.left !== null) {
      const weight = node.value;
      if (i < weight) {
        node = node.left;
      } else {
        i -= weight; // skip the whole left subtree
        this.t.set('i', i);
        node = node.right!;
      }
      this.nodes.pointer('cur', node);
    }
    const letter = this.text[node.id][i];
    this.nodes.drop('cur');
    return letter;
  }

  /** Join a second rope, built from `pieces`, to the end of this one. */
  concat(pieces: string[]): void {
    const other = this.build(pieces, 0, pieces.length);
    if (other !== null) {
      this.nodes.pointer('tail', other);
      this.join(other);
      this.nodes.drop('tail');
    }
  }

  /** Concatenate: one new root above this rope and the tree `other`. No text is copied. */
  private join(other: TracedNode | null): void {
    if (other === null) {
      return;
    }
    if (this.root === null) {
      this.root = other;
      this.nodes.pointer('root', this.root);
      return;
    }
    const weight = this.length(this.root);
    const node = this.nodes.create(weight);
    this.nodes.pointer('root', node);
    node.left = this.root;
    node.right = other;
    this.root = node;
  }

  /** Cut the rope after its first i characters. It keeps those; the rest is returned as a tree of its own. */
  split(i: number): TracedNode | null {
    const tail = this.cut(i);
    if (tail !== null) {
      this.nodes.pointer('tail', tail);
    }
    return tail;
  }

  /** Throw away a tree that `split` returned. */
  discard(tail: TracedNode | null): void {
    if (tail !== null) {
      this.nodes.drop('tail');
      this.release(tail);
    }
  }

  /** Split, without showing where the second tree is. */
  private cut(i: number): TracedNode | null {
    const [first, second] = this.splitUnder(this.root, i);
    if (first !== this.root) {
      this.root = first;
      this.nodes.pointer('root', this.root);
    }
    return second;
  }

  /** Cut the tree under `node` after its first i characters: [the part before, the part after]. */
  private splitUnder(node: TracedNode | null, i: number): [TracedNode | null, TracedNode | null] {
    if (node === null || i === 0) {
      return [null, node];
    }
    if (node.left === null) {
      const piece = this.text[node.id];
      if (i === piece.length) {
        return [node, null];
      }
      // The cut falls inside this piece: two shorter leaves replace it.
      const first = this.leaf(piece.slice(0, i));
      const second = this.leaf(piece.slice(i));
      this.nodes.free(node);
      return [first, second];
    }
    const weight = node.value;
    if (i < weight) {
      // The cut is in the left subtree: this node keeps what is after the cut.
      const [first, second] = this.splitUnder(node.left, i);
      if (node.left !== second) {
        node.left = second;
      }
      node.value = weight - i;
      return [first, node];
    }
    if (i === weight) {
      // The cut falls exactly between the two subtrees: this node is not needed any more.
      const first = node.left;
      const second = node.right;
      this.nodes.free(node);
      return [first, second];
    }
    // The cut is in the right subtree: this node keeps what is before the cut.
    const [first, second] = this.splitUnder(node.right, i - weight);
    if (second !== null && node.right !== first) {
      node.right = first;
    }
    return [node, second];
  }

  /** Put a piece of text, not empty, in before position i: one split and two concatenations. */
  insert(i: number, piece: string): void {
    const tail = this.split(i);
    const leaf = this.leaf(piece);
    this.join(leaf);
    if (tail !== null) {
      this.join(tail);
      this.nodes.drop('tail');
    }
  }

  /** Remove the characters from position i up to but not including j: two splits and one concatenation. */
  delete(i: number, j: number): void {
    const tail = this.split(j);
    const middle = this.cut(i);
    this.release(middle);
    if (tail !== null) {
      this.join(tail);
      this.nodes.drop('tail');
    }
  }

  /** Free every node of a tree that has been cut off. */
  private release(node: TracedNode | null): void {
    if (node === null) {
      return;
    }
    this.release(node.left);
    this.release(node.right);
    this.nodes.free(node);
  }

  /** The text under a node, read off its leaves from left to right. Untraced. */
  stringUnder(node: TracedNode | null): string {
    if (node === null) {
      return '';
    }
    if (node.left === null) {
      return this.text[node.id];
    }
    return this.stringUnder(node.left) + this.stringUnder(node.right);
  }

  /** The whole text. Untraced. */
  toString(): string {
    return this.stringUnder(this.root);
  }
}

type Operation = ['index' | 'split', number] | ['concat', string[]] | ['insert', number, string] | ['delete', number, number];

export function run(input: { pieces: string[]; operations: Operation[] }, t: Tracer): void {
  const rope = new Rope(t, input.pieces);
  t.set('text', rope.toString());
  let cutOff: TracedNode | null = null; // what the last split cut off: shown until the next operation
  for (const operation of input.operations) {
    rope.discard(cutOff);
    cutOff = null;
    if (operation[0] === 'index') {
      const letter = rope.index(operation[1]);
      t.note(`Character ${operation[1]} is "${letter}"`);
    } else if (operation[0] === 'concat') {
      rope.concat(operation[1]);
      t.set('text', rope.toString());
    } else if (operation[0] === 'split') {
      cutOff = rope.split(operation[1]);
      t.set('text', rope.toString());
      t.note(`Split after ${operation[1]} characters: "${rope.toString()}" and "${rope.stringUnder(cutOff)}"`);
    } else if (operation[0] === 'insert') {
      const [, i, piece] = operation;
      t.note(`Insert "${piece}" before character ${i}: split there, then join on the piece and the rest`);
      rope.insert(i, piece);
      t.set('text', rope.toString());
    } else if (operation[0] === 'delete') {
      const [, i, j] = operation;
      t.note(`Delete characters ${i} up to ${j}: split at both ends, then join the outer parts`);
      rope.delete(i, j);
      t.set('text', rope.toString());
    }
  }
}
