// Free-list allocation: the free blocks of a heap are kept in a list in address order. A request
// takes the first block big enough (first fit), the smallest (best fit) or the largest (worst fit)
// and splits off what it needs; a freed block is merged with free neighbours.
import type { TracedArray, TracedNode, TracedNodes, Tracer } from '#algoviz';

class FreeListAllocator {
  private readonly t: Tracer;
  private readonly fit: string;
  private readonly memory: TracedArray;
  private readonly blocks: TracedNodes;
  private readonly start = new Map<number, number>(); // node id -> address of the free block it stands for
  private readonly allocated = new Map<string, [number, number]>(); // name -> [address, size]
  private head: TracedNode | null;

  constructor(t: Tracer, size: number, fit: string) {
    this.t = t;
    this.fit = fit;
    // The first unit of every block is its header and holds the block's size.
    this.memory = t.array('memory', [size, ...new Array<number>(size - 1).fill(0)]);
    this.blocks = t.nodes('free list', 'list');
    this.head = this.newFreeBlock(0, size);
    this.blocks.pointer('head', this.head);
    this.showFreeSpace();
  }

  private newFreeBlock(address: number, size: number): TracedNode {
    const node = this.blocks.create(size);
    node.note(`@${address}`);
    this.start.set(node.id, address);
    return node;
  }

  private address(node: TracedNode): number {
    return this.start.get(node.id)!;
  }

  /** Reserve `size` units for `name`. Return the address, or -1 if no free block is big enough. */
  malloc(name: string, size: number): number {
    let prev: TracedNode | null = null;
    let node = this.head;
    let chosen: TracedNode | null = null;
    let chosenPrev: TracedNode | null = null;
    while (node !== null) {
      this.blocks.pointer('cur', node);
      const block = node.value;
      if (block >= size) {
        if (this.fit === 'first') {
          chosen = node;
          chosenPrev = prev;
          break;
        }
        if (
          chosen === null ||
          (this.fit === 'best' && block < chosen.peek()) ||
          (this.fit === 'worst' && block > chosen.peek())
        ) {
          chosen = node;
          chosenPrev = prev;
          this.blocks.pointer('choice', chosen);
        }
      }
      prev = node;
      node = node.next;
    }
    if (this.head !== null) {
      this.blocks.drop('cur');
    }
    if (chosen !== null && this.fit !== 'first') {
      this.blocks.drop('choice');
    }
    if (chosen === null) {
      this.t.note(`No free block holds ${size} units, although ${this.totalFree()} units are free: ${name} fails`);
      return -1;
    }

    const address = this.address(chosen);
    const left = chosen.peek() - size;
    if (left === 0) {
      // An exact fit: the whole block leaves the free list.
      if (chosenPrev === null) {
        this.head = chosen.next;
        this.blocks.pointer('head', this.head);
      } else {
        chosenPrev.next = chosen.next;
      }
      this.blocks.free(chosen);
    } else {
      // Split: the front is handed out and the rest stays free.
      chosen.value = left;
      this.start.set(chosen.id, address + size);
      chosen.note(`@${address + size}`);
      this.memory.set(address + size, left);
    }
    this.memory.set(address, size);
    this.memory.range(name, address, address + size - 1);
    this.allocated.set(name, [address, size]);
    this.showFreeSpace();
    return address;
  }

  /** Return `name`'s block to the free list, merging it with a free block on either side.
   * A name that holds no block (its malloc failed) is ignored. */
  free(name: string): void {
    const entry = this.allocated.get(name);
    if (entry === undefined) {
      return;
    }
    this.allocated.delete(name);
    const [address, size] = entry;
    this.memory.range(name, 1, 0);
    // Find its place in address order: after prev, before node.
    let prev: TracedNode | null = null;
    let node = this.head;
    while (node !== null && this.address(node) < address) {
      this.blocks.pointer('cur', node);
      prev = node;
      node = node.next;
    }
    if (prev !== null) {
      this.blocks.drop('cur');
    }
    const block = this.newFreeBlock(address, size);
    block.next = node;
    if (prev === null) {
      this.head = block;
      this.blocks.pointer('head', this.head);
    } else {
      prev.next = block;
    }

    if (node !== null && address + size === this.address(node)) {
      // The block after is free too: absorb it.
      const following = node.value;
      block.value = size + following;
      this.memory.set(address, size + following);
      this.memory.set(address + size, 0); // its header is now ordinary space
      block.next = node.next;
      this.blocks.free(node);
    }
    if (prev !== null && this.address(prev) + prev.peek() === address) {
      // The block before is free too: it absorbs this one.
      const preceding = prev.value;
      const merged = preceding + block.peek();
      prev.value = merged;
      this.memory.set(this.address(prev), merged);
      this.memory.set(address, 0);
      prev.next = block.next;
      this.blocks.free(block);
    }
    this.showFreeSpace();
  }

  totalFree(): number {
    let total = 0;
    let node = this.head;
    while (node !== null) {
      total += node.peek();
      node = node.next;
    }
    return total;
  }

  largestFree(): number {
    let largest = 0;
    let node = this.head;
    while (node !== null) {
      largest = Math.max(largest, node.peek());
      node = node.next;
    }
    return largest;
  }

  /** Fragmentation at a glance: all the free space, and the most of it one request can get. */
  private showFreeSpace(): void {
    this.t.set('total free', this.totalFree());
    this.t.set('largest free block', this.largestFree());
  }

  /** [address, size] of every free block, in list order. Untraced. */
  freeBlocks(): number[][] {
    const blocks: number[][] = [];
    let node = this.head;
    while (node !== null) {
      blocks.push([this.address(node), node.peek()]);
      node = node.next;
    }
    return blocks;
  }
}

export function run(
  input: { size: number; fit: string; requests: (['malloc', string, number] | ['free', string])[] },
  t: Tracer,
): void {
  const allocator = new FreeListAllocator(t, input.size, input.fit);
  for (const request of input.requests) {
    if (request[0] === 'malloc') {
      allocator.malloc(request[1], request[2]);
    } else if (request[0] === 'free') {
      allocator.free(request[1]);
    }
  }
}
