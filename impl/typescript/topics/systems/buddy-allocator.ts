// Buddy allocator: a heap of 2^k units is handed out in blocks whose sizes are powers of two. A
// request is rounded up to a power of two, and a larger free block is split in halves, called
// buddies, until one half is the right size. When a block is freed and its buddy is free and whole,
// the two merge back into the block they were split from.
import type { TracedArray, TracedBuckets, TracedNode, TracedNodes, Tracer } from '#algoviz';

class BuddyAllocator {
  private readonly t: Tracer;
  private readonly top: number = 0; // the heap is one block of 2^top units
  private readonly memory: TracedArray;
  private readonly tree: TracedNodes;
  private readonly freeLists: TracedBuckets;
  private readonly blocks = new Map<string, TracedNode>(); // `${address},${order}` -> the block's node
  private readonly allocated = new Map<string, [number, number, number]>(); // name -> [address, order, units asked for]
  private wasted = 0;

  constructor(t: Tracer, size: number) {
    this.t = t;
    while (2 ** this.top < size) {
      this.top += 1;
    }
    // The first unit of every block, free or allocated, holds the block's size.
    this.memory = t.array('memory', [size, ...new Array<number>(size - 1).fill(0)]);
    this.tree = t.nodes('blocks', 'tree');
    this.freeLists = t.buckets('free lists', this.top + 1); // list k holds the free blocks of 2^k units
    const root = this.newBlock(0, this.top);
    this.tree.pointer('root', root);
    this.freeLists.put(this.top, 0, null, '@0');
  }

  private newBlock(address: number, order: number): TracedNode {
    const node = this.tree.create(2 ** order);
    node.note(`@${address}`);
    this.blocks.set(`${address},${order}`, node);
    return node;
  }

  private block(address: number, order: number): TracedNode {
    return this.blocks.get(`${address},${order}`)!;
  }

  /** Give `name` a block of at least `units` units. Return its address, or -1. */
  malloc(name: string, units: number): number {
    let order = 0;
    while (2 ** order < units) {
      order += 1;
    }
    let k = order;
    while (k <= this.top) {
      this.freeLists.probe(k);
      if (this.freeLists.size(k) > 0) {
        break;
      }
      k += 1; // nothing free of this size: look at the next size up
    }
    if (k > this.top) {
      this.t.note(`No free block has ${2 ** order} or more units: ${name} fails`);
      return -1;
    }

    const address = this.freeLists.key(k, 0);
    this.freeLists.remove(k, 0);
    while (k > order) {
      // Split: keep the lower half and put its buddy, the upper half, on the free list.
      k -= 1;
      const buddy = address + 2 ** k;
      const parent = this.block(address, k + 1);
      parent.mark('visited');
      parent.left = this.newBlock(address, k);
      parent.right = this.newBlock(buddy, k);
      this.memory.set(address, 2 ** k);
      this.memory.set(buddy, 2 ** k);
      this.freeLists.put(k, buddy, null, `@${buddy}`);
    }
    this.block(address, order).mark('done');
    this.memory.range(name, address, address + 2 ** order - 1);
    this.allocated.set(name, [address, order, units]);
    this.wasted += 2 ** order - units;
    this.t.set('wasted inside blocks', this.wasted);
    return address;
  }

  /** Return `name`'s block, merging it with its buddy for as long as the buddy is free.
   * A name that holds no block is ignored. */
  free(name: string): void {
    const entry = this.allocated.get(name);
    if (entry === undefined) {
      return;
    }
    this.allocated.delete(name);
    let [address, order] = entry;
    const units = entry[2];
    this.wasted -= 2 ** order - units;
    this.t.set('wasted inside blocks', this.wasted);
    this.memory.range(name, 1, 0);
    this.block(address, order).mark('idle');
    while (order < this.top) {
      const buddy = address ^ (2 ** order); // the other half of the block this one was split from
      this.freeLists.probe(order);
      let found = -1;
      for (let i = 0; i < this.freeLists.size(order); i++) {
        if (this.freeLists.key(order, i) === buddy) {
          found = i;
          break;
        }
      }
      if (found < 0) {
        break; // the buddy is in use, or split: no merge
      }
      this.freeLists.remove(order, found);
      const low = Math.min(address, buddy);
      this.memory.set(Math.max(address, buddy), 0); // the upper half's header becomes ordinary space
      this.memory.set(low, 2 ** (order + 1));
      this.tree.free(this.takeBlock(low, order));
      this.tree.free(this.takeBlock(low + 2 ** order, order));
      this.block(low, order + 1).mark('idle');
      address = low;
      order += 1;
    }
    this.freeLists.put(order, address, null, `@${address}`);
  }

  private takeBlock(address: number, order: number): TracedNode {
    const node = this.block(address, order);
    this.blocks.delete(`${address},${order}`);
    return node;
  }
}

export function run(input: { size: number; requests: (['malloc', string, number] | ['free', string])[] }, t: Tracer): void {
  t.legend('done', 'Allocated');
  t.legend('visited', 'Split');
  const allocator = new BuddyAllocator(t, input.size);
  for (const request of input.requests) {
    if (request[0] === 'malloc') {
      allocator.malloc(request[1], request[2]);
    } else if (request[0] === 'free') {
      allocator.free(request[1]);
    }
  }
}
