// Ukkonen's algorithm: build the suffix tree of a text online, one character at a time, in O(n).
import type { TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

const ROOT = 0;

/**
 * A compressed trie of every suffix of the text. Each link carries a piece of the text, kept
 * as two positions: `start`, and `stop` for an internal node or the global end for a leaf.
 *
 * The active point (node, edge, length) is where the next suffix to be added ends: `length`
 * characters down the link out of `node` that begins with the character at position `edge`.
 * `remainder` counts the suffixes still waiting to be added.
 */
class SuffixTree {
  private readonly text: TracedText;
  private readonly s: string;
  private readonly t: Tracer;
  readonly tree: TracedNodes;
  private readonly start: number[] = [];
  private readonly stop: number[] = []; // the last position of an internal node's link; unused for a leaf
  private readonly isLeaf: boolean[] = [];
  private readonly link: number[] = []; // the suffix link of an internal node
  private readonly parent: number[] = [];
  private readonly children: Map<string, number>[] = []; // by first character of the link
  private readonly drawn: string[] = []; // the label the link from the parent is drawn with
  readonly visual: TracedNode[] = [];
  private readonly names: string[] = [];
  readonly leaves: number[] = []; // in the order made
  private end = -1; // the global end: every leaf's link runs to here
  private internal = 0; // internal nodes made so far, named A, B, C...
  private activeNode = ROOT;
  private activeEdge = 0;
  private activeLength = 0;
  remainder = 0;

  constructor(text: TracedText, t: Tracer) {
    this.text = text;
    this.s = text.toString();
    this.t = t;
    this.tree = t.nodes('suffix tree', 'tree');
    this.newNode(-1, -1, false, 'R');
  }

  private newNode(start: number, stop: number, leaf: boolean, name: string): number {
    const v = this.start.length;
    this.start.push(start);
    this.stop.push(stop);
    this.isLeaf.push(leaf);
    this.link.push(ROOT);
    this.parent.push(-1);
    this.children.push(new Map());
    this.drawn.push('');
    this.names.push(name);
    this.visual.push(this.tree.create(v, name));
    return v;
  }

  private last(v: number): number {
    return this.isLeaf[v] ? this.end : this.stop[v];
  }

  private edgeLength(v: number): number {
    return this.last(v) - this.start[v] + 1;
  }

  /** Make v the child of `above` on the link that begins with v's first character, and draw that link. */
  private hang(above: number, v: number): void {
    const label = this.s.slice(this.start[v], this.last(v) + 1);
    this.children[above].set(label[0], v);
    this.visual[above].setChild(label, this.visual[v]);
    if (this.parent[v] === above && this.drawn[v] !== '' && this.drawn[v] !== label) {
      this.visual[above].setChild(this.drawn[v], null); // the old drawing of the same link
    }
    this.parent[v] = above;
    this.drawn[v] = label;
  }

  private setLink(v: number, target: number): void {
    this.link[v] = target;
    this.visual[v].note('→' + this.names[target]);
  }

  showActive(): void {
    const edge = this.activeLength > 0 ? this.s[this.activeEdge] : '-';
    this.tree.pointer('active', this.visual[this.activeNode]);
    this.t.set('active point', `(${this.names[this.activeNode]}, ${edge}, ${this.activeLength})`);
  }

  private showRemainder(i: number): void {
    this.t.set('remainder', this.remainder);
    this.text.range('remainder', i - this.remainder + 1, i);
  }

  /** Phase i: add every suffix that ends with the character at position i. */
  extend(i: number): void {
    this.end = i; // rule 1: every leaf grows by one character, and no leaf is visited
    this.redrawLeaves();
    this.remainder += 1;
    this.showRemainder(i);
    let lastNew = -1; // the internal node made last in this phase, waiting for its suffix link
    while (this.remainder > 0) {
      if (this.activeLength === 0) {
        this.activeEdge = i;
      }
      const c = this.text.get(this.activeEdge);
      const nxt = this.children[this.activeNode].get(c);
      if (nxt === undefined) {
        // Rule 2: nothing leaves the active node with this character. Hang a new leaf there.
        this.newLeaf(this.activeNode, i);
        if (lastNew >= 0) {
          this.setLink(lastNew, this.activeNode);
          lastNew = -1;
        }
      } else {
        const length = this.edgeLength(nxt);
        if (this.activeLength >= length) {
          // The active point lies beyond this link: walk down to the node at its end and try again.
          this.activeEdge += length;
          this.activeLength -= length;
          this.activeNode = nxt;
          this.showActive();
          continue;
        }
        if (this.text.equal(this.start[nxt] + this.activeLength, this.text, i)) {
          // Rule 3: the suffix is already in the tree. So are all shorter ones: the phase ends.
          if (lastNew >= 0) {
            this.setLink(lastNew, this.activeNode);
            lastNew = -1;
          }
          this.activeLength += 1;
          this.showActive();
          this.t.note(`'${this.s[i]}' already follows the active point: rule 3, the phase ends ` +
            `with ${this.remainder} suffix${this.remainder > 1 ? 'es' : ''} still to add`);
          break;
        }
        // Rule 2 inside a link: split it at the active point and hang a new leaf from the new node.
        const split = this.split(nxt);
        this.newLeaf(split, i);
        if (lastNew >= 0) {
          this.setLink(lastNew, split);
        }
        lastNew = split;
      }
      this.remainder -= 1;
      this.showRemainder(i);
      if (this.activeNode === ROOT && this.activeLength > 0) {
        this.activeLength -= 1; // the next suffix is one character shorter: drop its first character
        this.activeEdge = i - this.remainder + 1;
      } else if (this.activeNode !== ROOT) {
        this.activeNode = this.link[this.activeNode]; // the same place for the next shorter suffix
      }
      this.showActive();
    }
  }

  private newLeaf(above: number, i: number): number {
    const leaf = this.newNode(i, -1, true, String(i - this.remainder + 1)); // named by the suffix it ends
    this.leaves.push(leaf);
    this.hang(above, leaf);
    return leaf;
  }

  /** Put a new internal node on the link to `nxt`, `activeLength` characters down. */
  private split(nxt: number): number {
    const above = this.activeNode;
    const old = this.drawn[nxt];
    this.t.note(`Split the link "${old}" after "${old.slice(0, this.activeLength)}"`);
    const mid = this.newNode(this.start[nxt], this.start[nxt] + this.activeLength - 1, false, String.fromCharCode('A'.charCodeAt(0) + this.internal));
    this.internal += 1;
    this.hang(above, mid);
    this.start[nxt] += this.activeLength;
    this.hang(mid, nxt);
    this.visual[above].setChild(old, null);
    return mid;
  }

  /** Only the drawing: each leaf's link ends at the global end, so in memory nothing changes. */
  private redrawLeaves(): void {
    for (const leaf of this.leaves) {
      this.hang(this.parent[leaf], leaf);
    }
  }
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Leaf');
  const text = t.text('text', input.text);
  const tree = new SuffixTree(text, t);
  tree.tree.pointer('root', tree.visual[ROOT]);
  tree.showActive();
  for (let i = 0; i < text.size(); i++) {
    text.pointer('i', i);
    t.set('end', i);
    tree.extend(i);
  }
  text.pointer('i', -1);
  if (tree.remainder > 0) { // only when the text does not end with a unique character
    text.range('remainder', 0, -1);
  }
  for (const leaf of tree.leaves) {
    tree.visual[leaf].mark('done');
  }
  t.note(`${tree.leaves.length} leaves, one for each suffix, and the $ keeps every suffix from ending inside another`);
}
