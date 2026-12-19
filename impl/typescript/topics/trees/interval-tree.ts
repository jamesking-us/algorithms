// An interval tree: a binary search tree of intervals in which every node knows the largest end point below it.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const LOW = 0; // where a node keeps the two ends of its interval
const HIGH = 1;

/** How an interval is written in captions. */
function show(low: number, high: number): string {
  return `[${low}, ${high}]`;
}

/**
 * Closed intervals `[low, high]` of integers, with queries for the ones that overlap a given interval.
 *
 * The tree is a binary search tree ordered by `low` (and by `high` among equal lows). Each
 * node also stores `max`: the largest `high` among the intervals in its subtree. That one
 * number lets a query rule out a whole subtree without looking inside it.
 *
 * Nothing here rebalances the tree: the intervals are expected in an order that keeps it
 * shallow. A real one adds `max` to a red-black tree and repairs it in every rotation.
 */
export class IntervalTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly maxes: number[] = []; // the largest end point in each node's subtree, by node id
  private readonly marked: TracedNode[] = []; // nodes still marked by the last query

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** Add an interval as a leaf and raise `max` on the way back up. False if it was already there. */
  insert(low: number, high: number): boolean {
    this.clearMarks();
    if (this.root === null) {
      this.root = this.create(low, high);
      this.nodes.pointer('root', this.root);
      return true;
    }
    // Walk down as in any binary search tree, remembering the path.
    const path: TracedNode[] = [];
    let goesLeft = false;
    let cur: TracedNode | null = this.root;
    while (cur !== null) {
      this.nodes.pointer('cur', cur);
      const start = cur.key(LOW);
      const end = cur.peekKey(HIGH);
      if (low === start && high === end) {
        this.nodes.drop('cur');
        return false;
      }
      path.push(cur);
      goesLeft = low < start || (low === start && high < end);
      cur = goesLeft ? cur.left : cur.right;
    }
    const node = this.create(low, high);
    if (goesLeft) {
      path[path.length - 1].left = node;
    } else {
      path[path.length - 1].right = node;
    }
    this.nodes.drop('cur');

    // Every node on the path has the new interval below it. Once one already reaches as far, so do all above it.
    while (path.length > 0 && this.maxes[path[path.length - 1].id] < high) {
      const above = path.pop()!;
      this.maxes[above.id] = high;
      above.note(`max ${high}`);
    }
    return true;
  }

  /** One stored interval that overlaps `[low, high]`, or null. A single walk down the tree. */
  findOverlap(low: number, high: number): TracedNode | null {
    this.clearMarks();
    if (this.root === null) {
      return null;
    }
    this.t.set('query', show(low, high));
    let cur: TracedNode | null = this.root;
    let found: TracedNode | null = null;
    while (cur !== null && found === null) {
      this.nodes.pointer('cur', cur);
      const start = cur.key(LOW);
      const end = cur.key(HIGH);
      const left: TracedNode | null = cur.left;
      if (start <= high && low <= end) {
        found = cur;
      } else if (left !== null && this.maxes[left.id] >= low) {
        // Something on the left ends at or after `low`. If even that does not overlap, it starts
        // after `high`, and everything on the right starts later still.
        const right = cur.right;
        if (right !== null) {
          this.t.note(`The left subtree reaches ${this.maxes[left.id]}, as far as the query: `
            + 'if nothing there overlaps, nothing on the right can, so the right subtree is skipped');
          this.reject(right);
        }
        cur = left;
      } else {
        if (left !== null) {
          this.t.note(`The left subtree reaches only ${this.maxes[left.id]}: `
            + `every interval there ends before ${low}, so the whole subtree is skipped`);
          this.reject(left);
        }
        cur = cur.right;
      }
    }
    if (found !== null) {
      this.t.note(`${show(found.peekKey(LOW), found.peekKey(HIGH))} overlaps ${show(low, high)}`);
      this.accept(found);
    } else {
      this.t.note(`The walk fell off the tree: nothing overlaps ${show(low, high)}`);
    }
    this.nodes.drop('cur');
    return found;
  }

  /** Every stored interval that overlaps `[low, high]`, in increasing order of `low`. */
  findAll(low: number, high: number): TracedNode[] {
    this.clearMarks();
    const found: TracedNode[] = [];
    if (this.root === null) {
      return found;
    }
    this.t.set('query', show(low, high));
    this.collect(this.root, low, high, found);
    this.nodes.drop('cur');
    this.t.set('overlaps', found.length);
    return found;
  }

  /** Add the overlapping intervals of this subtree to `found`, in order, skipping what cannot overlap. */
  collect(node: TracedNode | null, low: number, high: number, found: TracedNode[]): void {
    if (node === null) {
      return;
    }
    if (this.maxes[node.id] < low) {
      this.t.note(`The subtree under ${show(node.peekKey(LOW), node.peekKey(HIGH))} reaches only `
        + `${this.maxes[node.id]}: every interval in it ends before ${low}, so it is skipped`);
      this.reject(node);
      return;
    }
    this.collect(node.left, low, high, found);
    this.nodes.pointer('cur', node);
    const start = node.key(LOW);
    const end = node.key(HIGH);
    if (start <= high && low <= end) {
      this.accept(node);
      found.push(node);
    }
    const right = node.right;
    if (start <= high) {
      this.collect(right, low, high, found);
    } else if (right !== null) {
      this.t.note(`${show(start, end)} starts after ${high}, and everything to its right starts later still: `
        + 'the right subtree is skipped');
      this.reject(right);
    }
  }

  /** A new leaf holding the two ends of its interval. The largest end point below it is its own. */
  create(low: number, high: number): TracedNode {
    this.maxes.push(high);
    const node = this.nodes.createKeys([low, high]);
    node.note(`max ${high}`);
    return node;
  }

  /** Mark a node whose interval is part of the answer. */
  accept(node: TracedNode): void {
    node.mark('path');
    this.marked.push(node);
  }

  /** Mark the top of a subtree that a query ruled out without entering it. */
  reject(node: TracedNode): void {
    node.mark('rejected');
    this.marked.push(node);
  }

  /** Remove the marks the last query left. */
  clearMarks(): void {
    for (const node of this.marked) {
      node.mark('idle');
    }
    this.marked.length = 0;
  }

  /** The intervals in increasing order, untraced. */
  toArray(): [number, number][] {
    const intervals: [number, number][] = [];
    const stack: TracedNode[] = [];
    let node = this.root;
    while (stack.length > 0 || node !== null) {
      while (node !== null) {
        stack.push(node);
        node = node.left;
      }
      const top = stack.pop()!;
      intervals.push([top.peekKey(LOW), top.peekKey(HIGH)]);
      node = top.right;
    }
    return intervals;
  }
}

export function run(input: { operations: [string, number, number][] }, t: Tracer): void {
  const tree = new IntervalTree(t);
  for (const [name, low, high] of input.operations) {
    if (name === 'insert') {
      tree.insert(low, high);
    } else if (name === 'find_overlap') {
      tree.findOverlap(low, high);
    } else if (name === 'find_all') {
      tree.findAll(low, high);
    }
  }
}
