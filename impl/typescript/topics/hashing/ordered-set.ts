// An ordered set: a set that keeps its keys in order, so it can answer "what is the nearest key?".
import type { TracedList, TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * A set of integers kept in a binary search tree.
 *
 * A hash set can only say whether a key is present. This one can also find the smallest
 * and largest keys, the nearest key on either side of a value, and every key in a range.
 */
export class OrderedSet {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private count = 0;
  private shown: TracedNode[] = []; // nodes marked by the last range query
  private bestShown = false;

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** Take down what the previous query left on screen. */
  private tidy(): void {
    if (this.bestShown) {
      this.nodes.drop('best');
      this.bestShown = false;
    }
    for (const node of this.shown) {
      node.mark('idle');
    }
    this.shown = [];
  }

  /** Add a key. Returns false if it was already there. */
  add(key: number): boolean {
    this.tidy();
    if (this.root === null) {
      this.root = this.nodes.create(key);
      this.nodes.pointer('root', this.root);
      this.count += 1;
      return true;
    }
    let cur = this.root;
    while (true) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (key === here) {
        this.nodes.drop('cur');
        return false;
      }
      if (key < here) {
        if (cur.left === null) {
          cur.left = this.nodes.create(key);
          break;
        }
        cur = cur.left;
      } else {
        if (cur.right === null) {
          cur.right = this.nodes.create(key);
          break;
        }
        cur = cur.right;
      }
    }
    this.nodes.drop('cur');
    this.count += 1;
    return true;
  }

  contains(key: number): boolean {
    this.tidy();
    let cur = this.root;
    let found = false;
    while (cur !== null && !found) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (key === here) {
        found = true;
      } else if (key < here) {
        cur = cur.left;
      } else {
        cur = cur.right;
      }
    }
    if (this.root !== null) {
      this.nodes.drop('cur');
    }
    return found;
  }

  /** The smallest key: keep going left. null if the set is empty. */
  first(): number | null {
    this.tidy();
    if (this.root === null) {
      return null;
    }
    let cur = this.root;
    this.nodes.pointer('cur', cur);
    while (cur.left !== null) {
      cur = cur.left;
      this.nodes.pointer('cur', cur);
    }
    const key = cur.value;
    this.nodes.drop('cur');
    return key;
  }

  /** The largest key: keep going right. null if the set is empty. */
  last(): number | null {
    this.tidy();
    if (this.root === null) {
      return null;
    }
    let cur = this.root;
    this.nodes.pointer('cur', cur);
    while (cur.right !== null) {
      cur = cur.right;
      this.nodes.pointer('cur', cur);
    }
    const key = cur.value;
    this.nodes.drop('cur');
    return key;
  }

  /** The largest key that is x or smaller, or null if every key is larger. */
  floor(x: number): number | null {
    this.tidy();
    let best: TracedNode | null = null;
    let cur = this.root;
    while (cur !== null) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (here > x) {
        cur = cur.left; // too large, and so is everything to its right
      } else {
        // Small enough. Anything better is larger than this key, so it is to the right.
        best = cur;
        this.nodes.pointer('best', best);
        this.bestShown = true;
        if (here === x) {
          break;
        }
        cur = cur.right;
      }
    }
    if (this.root !== null) {
      this.nodes.drop('cur');
    }
    return best === null ? null : best.peek();
  }

  /** The smallest key that is x or larger, or null if every key is smaller. */
  ceiling(x: number): number | null {
    this.tidy();
    let best: TracedNode | null = null;
    let cur = this.root;
    while (cur !== null) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      if (here < x) {
        cur = cur.right; // too small, and so is everything to its left
      } else {
        // Large enough. Anything better is smaller than this key, so it is to the left.
        best = cur;
        this.nodes.pointer('best', best);
        this.bestShown = true;
        if (here === x) {
          break;
        }
        cur = cur.left;
      }
    }
    if (this.root !== null) {
      this.nodes.drop('cur');
    }
    return best === null ? null : best.peek();
  }

  /** Append every key from low to high, in increasing order, to the output. */
  range(low: number, high: number, out: TracedList<number>): void {
    this.tidy();
    this.collect(this.root, low, high, out);
  }

  private collect(node: TracedNode | null, low: number, high: number, out: TracedList<number>): void {
    if (node === null) {
      return;
    }
    this.t.enter('collect', { node: node.peek() });
    const here = node.value;
    if (low < here) {
      this.collect(node.left, low, high, out); // the left subtree may hold keys in the range
    }
    if (low <= here && here <= high) {
      out.append(here);
      node.mark('path');
      this.shown.push(node);
    }
    if (here < high) {
      this.collect(node.right, low, high, out); // and so may the right
    }
    this.t.exit();
  }

  /** The keys in increasing order, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    const stack: TracedNode[] = [];
    let node = this.root;
    while (stack.length > 0 || node !== null) {
      while (node !== null) {
        stack.push(node);
        node = node.left;
      }
      const top = stack.pop()!;
      keys.push(top.peek());
      node = top.right;
    }
    return keys;
  }
}

export function run(input: { operations: [string, ...number[]][] }, t: Tracer): void {
  const keys = new OrderedSet(t);
  let result: TracedList<number> | null = null;
  for (const operation of input.operations) {
    const name = operation[0];
    if (name === 'add') {
      keys.add(operation[1]);
    } else if (name === 'contains') {
      keys.contains(operation[1]);
    } else if (name === 'first') {
      const key = keys.first();
      t.note(key === null ? 'The set is empty' : `The smallest key is ${key}`);
    } else if (name === 'last') {
      const key = keys.last();
      t.note(key === null ? 'The set is empty' : `The largest key is ${key}`);
    } else if (name === 'floor') {
      const x = operation[1];
      const key = keys.floor(x);
      t.note(key === null ? `No key is ${x} or smaller` : `The largest key that is ${x} or smaller is ${key}`);
    } else if (name === 'ceiling') {
      const x = operation[1];
      const key = keys.ceiling(x);
      t.note(key === null ? `No key is ${x} or larger` : `The smallest key that is ${x} or larger is ${key}`);
    } else if (name === 'range') {
      if (result === null) {
        result = t.list('result');
      }
      keys.range(operation[1], operation[2], result);
    }
  }
}
