// Adaptive replacement cache (ARC): a cache of c pages split between T1, pages seen once lately,
// and T2, pages seen at least twice. Two ghost lists, B1 and B2, remember the pages recently evicted
// from each. A miss that finds its page in a ghost list shows which side was evicted too soon, and
// moves the target size p of T1 towards that side.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const HIT = 0;
const GHOST = 1;
const MISS = 2;

/** One of ARC's four lists, least recently used first, drawn as a linked list. */
class PageList {
  private readonly nodes: TracedNodes;
  private readonly label: TracedNode;
  private readonly items: TracedNode[] = [];

  constructor(t: Tracer, name: string) {
    this.nodes = t.nodes(name, 'list');
    // The first node only carries the list's name; the pages hang off it.
    this.label = this.nodes.create(0, name);
    this.nodes.pointer('head', this.label);
  }

  size(): number {
    return this.items.length;
  }

  /** Where the page is in the list, or -1. A cache finds it with a hash table, so this is not traced. */
  find(page: number): number {
    for (const [i, node] of this.items.entries()) {
      if (node.peek() === page) {
        return i;
      }
    }
    return -1;
  }

  /** Add a page at the most recently used end. */
  push(page: number): void {
    const node = this.nodes.create(page);
    const last = this.items.length > 0 ? this.items[this.items.length - 1] : this.label;
    last.next = node;
    this.items.push(node);
  }

  /** Take out the page at position i (0 is the least recently used) and return it. */
  remove(i: number): number {
    const node = this.items.splice(i, 1)[0];
    const page = node.peek();
    const before = i > 0 ? this.items[i - 1] : this.label;
    before.next = node.next;
    this.nodes.free(node);
    return page;
  }
}

class Arc {
  private readonly t: Tracer;
  private readonly c: number;
  p = 0; // the target size of T1
  readonly t1: PageList;
  private readonly t2: PageList;
  private readonly b1: PageList;
  private readonly b2: PageList;

  constructor(t: Tracer, capacity: number) {
    this.t = t;
    this.c = capacity;
    this.t1 = new PageList(t, 'T1');
    this.t2 = new PageList(t, 'T2');
    this.b1 = new PageList(t, 'B1');
    this.b2 = new PageList(t, 'B2');
    t.set('p', this.p);
  }

  /** Serve one reference. Return HIT, GHOST (a miss remembered by a ghost list) or MISS. */
  request(page: number): number {
    let i = this.t1.find(page);
    if (i >= 0) {
      this.t1.remove(i); // seen twice now: it moves to T2
      this.t2.push(page);
      return HIT;
    }
    i = this.t2.find(page);
    if (i >= 0) {
      this.t2.remove(i);
      this.t2.push(page);
      return HIT;
    }

    i = this.b1.find(page);
    if (i >= 0) {
      // Evicted from T1 too soon: T1 should be bigger.
      const delta = this.b1.size() >= this.b2.size() ? 1 : Math.floor(this.b2.size() / this.b1.size());
      this.p = Math.min(this.c, this.p + delta);
      this.t.set('p', this.p);
      this.replace(false);
      this.b1.remove(i);
      this.t2.push(page);
      return GHOST;
    }
    i = this.b2.find(page);
    if (i >= 0) {
      // Evicted from T2 too soon: T2 should be bigger, so T1 smaller.
      const delta = this.b2.size() >= this.b1.size() ? 1 : Math.floor(this.b1.size() / this.b2.size());
      this.p = Math.max(0, this.p - delta);
      this.t.set('p', this.p);
      this.replace(true);
      this.b2.remove(i);
      this.t2.push(page);
      return GHOST;
    }

    // A page not seen lately. Make room, and keep the ghost lists within their bounds.
    if (this.t1.size() + this.b1.size() === this.c) {
      if (this.t1.size() < this.c) {
        this.b1.remove(0);
        this.replace(false);
      } else {
        this.t1.remove(0); // B1 is empty and T1 fills the cache: its oldest page is forgotten
      }
    } else {
      const total = this.t1.size() + this.t2.size() + this.b1.size() + this.b2.size();
      if (total >= this.c) {
        if (total === 2 * this.c) {
          this.b2.remove(0);
        }
        this.replace(false);
      }
    }
    this.t1.push(page);
    return MISS;
  }

  /** Evict from the cache: from T1 if it is over its target p, otherwise from T2. The page
   * is remembered at the recent end of the matching ghost list. */
  replace(inB2: boolean): void {
    const size = this.t1.size();
    if (size > 0 && (size > this.p || (inB2 && size === this.p))) {
      this.b1.push(this.t1.remove(0));
    } else {
      this.b2.push(this.t2.remove(0));
    }
  }
}

/** One reference to a plain LRU cache, least recently used first. Untraced. Return whether it hit. */
function lruStep(recent: number[], page: number, capacity: number): boolean {
  const hit = recent.includes(page);
  if (hit) {
    recent.splice(recent.indexOf(page), 1);
  } else if (recent.length === capacity) {
    recent.shift();
  }
  recent.push(page);
  return hit;
}

/** Serve the references with ARC and with LRU, side by side. Return the hits of each. */
function compare(references: number[], capacity: number, t: Tracer): number[] {
  const table = t.table(
    'hits',
    ['ARC', 'LRU'],
    references.map((page) => String(page)),
  );
  const chart = t.plot('target', ['p', 'T1 size'], 'reference', 'pages');
  const cache = new Arc(t, capacity);
  const recent: number[] = [];
  const hits = [0, 0];
  for (let now = 0; now < references.length; now++) {
    const page = references[now];
    const outcome = cache.request(page);
    table.set(0, now, page);
    if (outcome === HIT) {
      hits[0] += 1;
      t.set('ARC hits', hits[0]);
      table.mark(0, now, 'target');
    } else {
      table.mark(0, now, outcome === GHOST ? 'pivot' : 'frontier');
    }
    table.set(1, now, page);
    if (lruStep(recent, page, capacity)) {
      hits[1] += 1;
      t.set('LRU hits', hits[1]);
      table.mark(1, now, 'target');
    } else {
      table.mark(1, now, 'frontier');
    }
    chart.add('p', now, cache.p);
    chart.add('T1 size', now, cache.t1.size());
  }
  return hits;
}

interface Input {
  references: number[];
  capacity: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Hit');
  t.legend('frontier', 'Miss');
  t.legend('pivot', 'Ghost hit');
  compare(input.references, input.capacity, t);
}
