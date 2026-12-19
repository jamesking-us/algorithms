// Slab allocator: memory for small objects of a few fixed sizes. Each size has a cache, and a
// cache takes whole pages, called slabs, each cut into equal slots for its objects. A cache keeps its
// slabs on three lists: full, partial and empty. An allocation uses a partial slab first, then an
// empty one, and only then takes a new page; a free can move a slab from full to partial or from
// partial to empty. Empty slabs stay with their cache, ready for reuse, until a reclaim gives their
// pages back.
import type { TracedBuckets, TracedGrid, Tracer } from '#algoviz';

const FULL = 0; // the lists of each cache
const PARTIAL = 1;
const EMPTY = 2;
const SIZE = 0; // column 0 of the pages table shows which cache owns the page

class Slab {
  readonly page: number;
  readonly objects: (string | null)[]; // the object in each slot

  constructor(page: number, slots: number) {
    this.page = page;
    this.objects = new Array<string | null>(slots).fill(null);
  }
}

class SlabAllocator {
  private readonly sizes: number[];
  private readonly pageSize: number;
  private readonly t: Tracer;
  private readonly views: TracedBuckets[];
  private readonly pages: TracedGrid;
  private readonly lists: Slab[][][]; // cache -> list -> slabs, as on screen
  private readonly owner: number[]; // the cache that owns each page, -1 if it is free
  private readonly where = new Map<string, [Slab, number, number]>(); // object -> (slab, slot, cache)

  constructor(sizes: number[], pageSize: number, pages: number, t: Tracer) {
    this.sizes = sizes;
    this.pageSize = pageSize;
    this.t = t;
    // One row of buckets per kind of list, with a bucket for each cache.
    const sizesShown = sizes.map((size) => String(size));
    this.views = ['full', 'partial', 'empty'].map((kind) => t.buckets(`${kind} slabs`, sizes.length, sizesShown));
    const most = Math.floor(pageSize / sizes[0]);
    this.pages = t.table(
      'pages',
      Array.from({ length: pages }, (_, p) => `page ${p}`),
      ['size', ...Array.from({ length: most }, (_, s) => String(s))],
    );
    this.lists = sizes.map(() => [[], [], []]);
    this.owner = new Array<number>(pages).fill(-1);
  }

  /** Move a slab from one of its cache's lists to the end of another. */
  private move(slab: Slab, cache: number, source: number, target: number): void {
    const index = this.lists[cache][source].indexOf(slab);
    this.lists[cache][source].splice(index, 1);
    this.views[source].remove(cache, index);
    this.lists[cache][target].push(slab);
    this.views[target].put(cache, slab.page, this.inUse(slab), `p${slab.page}`);
  }

  private inUse(slab: Slab): number {
    return slab.objects.filter((name) => name !== null).length;
  }

  /** Update the count of objects in use shown beside a slab on its list. */
  private showCount(slab: Slab, cache: number, kind: number): void {
    const index = this.lists[cache][kind].indexOf(slab);
    this.views[kind].setValue(cache, index, this.inUse(slab));
  }

  /** Take the lowest free page and cut it into slots for the cache's objects. */
  private newSlab(cache: number): Slab | null {
    let page = -1;
    for (let p = 0; p < this.owner.length; p++) {
      if (this.owner[p] < 0) {
        page = p;
        break;
      }
    }
    if (page < 0) {
      return null;
    }
    this.owner[page] = cache;
    const slab = new Slab(page, Math.floor(this.pageSize / this.sizes[cache]));
    this.pages.set(page, SIZE, this.sizes[cache]);
    for (let slot = 0; slot < slab.objects.length; slot++) {
      this.pages.mark(page, slot + 1, 'frontier'); // a free slot
    }
    this.lists[cache][EMPTY].push(slab);
    this.views[EMPTY].put(cache, page, 0, `p${page}`);
    return slab;
  }

  /** Place an object of `size` bytes in the smallest cache that fits it. */
  alloc(name: string, size: number): boolean {
    let cache = 0;
    while (cache < this.sizes.length && this.sizes[cache] < size) {
      cache += 1;
    }
    if (cache === this.sizes.length) {
      this.t.note(`No cache holds objects of ${size} bytes: ${name} fails`);
      return false;
    }
    this.t.set('cache', this.sizes[cache]);
    this.views[PARTIAL].probe(cache);
    let slab: Slab;
    if (this.lists[cache][PARTIAL].length > 0) {
      slab = this.lists[cache][PARTIAL][0];
    } else {
      this.views[EMPTY].probe(cache);
      if (this.lists[cache][EMPTY].length === 0) {
        if (this.newSlab(cache) === null) {
          this.t.note(
            `Every page belongs to a slab and the ${this.sizes[cache]}-byte cache has no free slot: ${name} fails`,
          );
          return false;
        }
      }
      slab = this.lists[cache][EMPTY][0];
      this.move(slab, cache, EMPTY, PARTIAL);
    }
    const slot = slab.objects.indexOf(null);
    slab.objects[slot] = name;
    this.pages.setText(slab.page, slot + 1, name);
    this.pages.mark(slab.page, slot + 1, 'done');
    this.where.set(name, [slab, slot, cache]);
    if (!slab.objects.includes(null)) {
      this.move(slab, cache, PARTIAL, FULL);
    } else {
      this.showCount(slab, cache, PARTIAL);
    }
    return true;
  }

  /** Give an object's slot back to its slab. A name that holds no object is ignored. */
  free(name: string): void {
    const entry = this.where.get(name);
    if (entry === undefined) {
      return;
    }
    this.where.delete(name);
    const [slab, slot, cache] = entry;
    const wasFull = !slab.objects.includes(null);
    slab.objects[slot] = null;
    this.pages.clear(slab.page, slot + 1);
    this.pages.mark(slab.page, slot + 1, 'frontier');
    if (wasFull) {
      this.move(slab, cache, FULL, PARTIAL);
    }
    if (this.inUse(slab) === 0) {
      this.move(slab, cache, PARTIAL, EMPTY);
    } else if (!wasFull) {
      this.showCount(slab, cache, PARTIAL);
    }
  }

  /** Give the pages of every empty slab back. Return how many were freed. */
  reclaim(): number {
    let freed = 0;
    for (let cache = 0; cache < this.sizes.length; cache++) {
      this.views[EMPTY].probe(cache);
      while (this.lists[cache][EMPTY].length > 0) {
        const slab = this.lists[cache][EMPTY].shift()!;
        this.views[EMPTY].remove(cache, 0);
        this.pages.clear(slab.page, SIZE);
        for (let slot = 0; slot < slab.objects.length; slot++) {
          this.pages.mark(slab.page, slot + 1, 'idle');
        }
        this.owner[slab.page] = -1;
        freed += 1;
      }
    }
    this.t.note(`Reclaim: ${freed} empty slabs give their pages back`);
    return freed;
  }
}

type Op = ['alloc', string, number] | ['free', string] | ['reclaim'];

export function run(input: { sizes: number[]; page_size: number; pages: number; ops: Op[] }, t: Tracer): void {
  t.legend('frontier', 'Free slot');
  t.legend('done', 'In use');
  const allocator = new SlabAllocator(input.sizes, input.page_size, input.pages, t);
  for (const op of input.ops) {
    if (op[0] === 'alloc') {
      allocator.alloc(op[1], op[2]);
    } else if (op[0] === 'free') {
      allocator.free(op[1]);
    } else {
      allocator.reclaim();
    }
  }
}
