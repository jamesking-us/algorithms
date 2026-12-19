// A skip list: a sorted linked list with express lanes, built by tossing coins.
import { Prng, type TracedNode, type TracedNodes, type Tracer } from '#algoviz';

// The name of the link at each level. Level 0 is the ordinary list; the others are express lanes.
const LINKS = ['next', 'L1', 'L2', 'L3'];

/**
 * Sorted keys in a linked list where some nodes also link far ahead.
 *
 * Every node is on level 0. Each node is also on level 1 with probability one half, on
 * level 2 with probability one quarter, and so on, decided by coin tosses when it is made.
 */
export class SkipList {
  private readonly t: Tracer;
  private readonly maxHeight: number;
  private readonly prng: Prng;
  private readonly nodes: TracedNodes;
  private readonly head: TracedNode;
  private height = 1; // the number of levels in use

  constructor(t: Tracer, maxHeight: number, prng: Prng) {
    this.t = t;
    this.maxHeight = maxHeight;
    this.prng = prng;
    this.nodes = t.nodes('list', 'list');
    // A node before every key, tall enough to start every lane.
    this.head = this.nodes.create(0, 'start');
    this.nodes.pointer('head', this.head);
  }

  /** At each level, the last node whose key is less than `key`. Found from the top lane down. */
  predecessors(key: number): TracedNode[] {
    const before = new Array<TracedNode>(this.maxHeight).fill(this.head);
    let cur = this.head;
    this.nodes.pointer('cur', cur);
    for (let level = this.height - 1; level >= 0; level--) {
      this.t.set('level', level);
      let ahead = cur.child(LINKS[level]);
      while (ahead !== null && ahead.value < key) {
        cur = ahead;
        this.nodes.pointer('cur', cur);
        ahead = cur.child(LINKS[level]);
      }
      before[level] = cur;
    }
    return before;
  }

  contains(key: number): boolean {
    const before = this.predecessors(key);
    const ahead = before[0].next;
    this.nodes.drop('cur');
    return ahead !== null && ahead.peek() === key;
  }

  /** Add a key at a height chosen by coin tosses. Returns false if it was already there. */
  insert(key: number): boolean {
    const before = this.predecessors(key);
    const ahead = before[0].next;
    if (ahead !== null && ahead.peek() === key) {
      this.nodes.drop('cur');
      return false;
    }
    const height = this.tossHeight();
    this.t.set('height', height);
    if (height > this.height) {
      this.height = height; // the lanes above start at the head, which `before` already holds
    }
    const node = this.nodes.create(key);
    for (let level = 0; level < height; level++) {
      const after = before[level].child(LINKS[level]);
      if (after !== null) {
        node.setChild(LINKS[level], after);
      }
      before[level].setChild(LINKS[level], node);
    }
    this.nodes.drop('cur');
    return true;
  }

  /** Unlink a key from every lane it is on. Returns false if it was not there. */
  remove(key: number): boolean {
    const before = this.predecessors(key);
    const target = before[0].next;
    if (target === null || target.peek() !== key) {
      this.nodes.drop('cur');
      return false;
    }
    for (let level = 0; level < this.height; level++) {
      if (before[level].child(LINKS[level]) !== target) {
        break;
      }
      before[level].setChild(LINKS[level], target.child(LINKS[level]));
    }
    this.nodes.free(target);
    while (this.height > 1 && this.head.child(LINKS[this.height - 1]) === null) {
      this.height -= 1;
    }
    this.nodes.drop('cur');
    return true;
  }

  /** One level, and one more for each head tossed in a row, up to the limit. */
  tossHeight(): number {
    let height = 1;
    while (height < this.maxHeight && this.prng.nextInt(2) === 1) {
      height += 1;
    }
    return height;
  }

  /** The keys in increasing order, untraced. */
  toArray(): number[] {
    const keys: number[] = [];
    let node = this.head.next;
    while (node !== null) {
      keys.push(node.peek());
      node = node.next;
    }
    return keys;
  }
}

interface Input {
  max_height: number;
  seed: number;
  operations: [string, number][];
}

export function run(input: Input, t: Tracer): void {
  const items = new SkipList(t, input.max_height, new Prng(input.seed));
  for (const [name, key] of input.operations) {
    if (name === 'insert') {
      items.insert(key);
    } else if (name === 'contains') {
      items.contains(key);
    } else if (name === 'remove') {
      items.remove(key);
    }
  }
}
