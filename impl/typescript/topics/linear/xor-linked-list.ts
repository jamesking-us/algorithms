// An XOR linked list: a doubly linked list in which each node keeps one link, the address of
// the node before it xor the address of the node after it.
import type { TracedGrid, Tracer } from '#algoviz';

const VALUE = 0; // the rows of the memory table
const LINK = 1;
const NULL = 0; // the address of no node

/** x written in `width` binary digits. */
function binary(x: number, width: number): string {
  let digits = '';
  for (let k = width - 1; k >= 0; k--) {
    digits += ((x >> k) & 1) === 1 ? '1' : '0';
  }
  return digits;
}

/**
 * A list of integers stored in a small memory of numbered cells.
 *
 * The node at address a keeps its value in memory[value][a] and, in memory[link][a],
 * prev xor next: the addresses of its two neighbours combined into one number. Address 0
 * means no node, so the ends of the list keep the address of their only neighbour.
 */
export class XorLinkedList {
  private readonly t: Tracer;
  private readonly capacity: number;
  private readonly width: number;
  private readonly memory: TracedGrid;
  private readonly free: number[]; // the allocator hands out the first free address
  private readonly used: boolean[];
  private head = NULL;
  private tail = NULL;
  private count = 0;

  constructor(t: Tracer, capacity: number, addresses: number[]) {
    this.t = t;
    this.capacity = capacity;
    this.width = Math.max(4, 32 - Math.clz32(capacity));
    this.memory = t.table('memory', ['value', 'link'], Array.from({ length: capacity }, (_, a) => String(a + 1)));
    this.free = [...addresses];
    this.used = new Array<boolean>(capacity + 1).fill(false);
    t.legend('active', 'Current node');
    t.legend('visited', 'Passed');
  }

  private allocate(): number {
    const address = this.free.shift()!;
    this.used[address] = true;
    return address;
  }

  private release(address: number): void {
    this.memory.clear(VALUE, address - 1);
    this.memory.clear(LINK, address - 1);
    this.used[address] = false;
    this.free.unshift(address);
  }

  private showEnds(): void {
    this.t.set('relink', null);
    this.t.set('head', this.head);
    this.t.set('tail', this.tail);
  }

  /** Replace neighbour `old` by `fresh` in the link at `address`: link xor old xor fresh. */
  private relink(address: number, old: number, fresh: number): void {
    const link = this.memory.get(LINK, address - 1);
    const w = this.width;
    const changed = link ^ old ^ fresh;
    this.t.set('relink', `${binary(link, w)} xor ${binary(old, w)} xor ${binary(fresh, w)} = ${binary(changed, w)}`);
    this.memory.set(LINK, address - 1, changed);
  }

  /** Add a value before the head. Returns false if memory is full. */
  pushFront(value: number): boolean {
    if (this.free.length === 0) {
      this.t.note('No free address: memory is full');
      return false;
    }
    const address = this.allocate();
    this.memory.set(VALUE, address - 1, value);
    this.memory.set(LINK, address - 1, NULL ^ this.head); // no node before it, the old head after it
    if (this.head !== NULL) {
      this.relink(this.head, NULL, address); // the old head's prev was 0 and is now the new node
    } else {
      this.tail = address;
    }
    this.head = address;
    this.count += 1;
    this.showEnds();
    return true;
  }

  /** Add a value after the tail. Returns false if memory is full. */
  pushBack(value: number): boolean {
    if (this.free.length === 0) {
      this.t.note('No free address: memory is full');
      return false;
    }
    const address = this.allocate();
    this.memory.set(VALUE, address - 1, value);
    this.memory.set(LINK, address - 1, this.tail ^ NULL); // the old tail before it, no node after it
    if (this.tail !== NULL) {
      this.relink(this.tail, NULL, address); // the old tail's next was 0 and is now the new node
    } else {
      this.head = address;
    }
    this.tail = address;
    this.count += 1;
    this.showEnds();
    return true;
  }

  /** Remove the head and return its value, or null if the list is empty. */
  popFront(): number | null {
    if (this.head === NULL) {
      this.t.note('The list is empty');
      return null;
    }
    const address = this.head;
    const value = this.memory.get(VALUE, address - 1);
    const after = this.memory.get(LINK, address - 1) ^ NULL; // the head has no node before it
    if (after !== NULL) {
      this.relink(after, address, NULL);
    } else {
      this.tail = NULL;
    }
    this.head = after;
    this.release(address);
    this.count -= 1;
    this.showEnds();
    return value;
  }

  /** Remove the tail and return its value, or null if the list is empty. */
  popBack(): number | null {
    if (this.tail === NULL) {
      this.t.note('The list is empty');
      return null;
    }
    const address = this.tail;
    const value = this.memory.get(VALUE, address - 1);
    const before = this.memory.get(LINK, address - 1) ^ NULL; // the tail has no node after it
    if (before !== NULL) {
      this.relink(before, address, NULL);
    } else {
      this.head = NULL;
    }
    this.tail = before;
    this.release(address);
    this.count -= 1;
    this.showEnds();
    return value;
  }

  /**
   * The values met going from `cur` away from its neighbour `prev`, to the end of the list.
   *
   * At each node the address ahead is prev xor link: knowing where we came from cancels
   * it out of the link and leaves where we go next.
   */
  walk(prev: number, cur: number): number[] {
    const values: number[] = [];
    const passed: number[] = [];
    let steps = 0;
    while (cur !== NULL && steps < this.count) {
      if (cur > this.capacity || !this.used[cur]) {
        this.t.note(`Address ${cur} holds no node: the two addresses were not neighbours`);
        break;
      }
      this.t.set('prev', prev);
      this.t.set('cur', cur);
      this.memory.mark(VALUE, cur - 1, 'active');
      values.push(this.memory.get(VALUE, cur - 1));
      this.t.set('values', values.map((v) => String(v)).join(' '));
      const link = this.memory.get(LINK, cur - 1);
      const ahead = prev ^ link;
      const w = this.width;
      this.t.set('next', `prev xor link = ${binary(prev, w)} xor ${binary(link, w)} = ${binary(ahead, w)} = ${ahead}`);
      this.memory.mark(VALUE, cur - 1, 'visited');
      passed.push(cur);
      prev = cur;
      cur = ahead;
      steps += 1;
    }
    for (const address of passed) {
      this.memory.mark(VALUE, address - 1, 'idle');
    }
    for (const name of ['prev', 'cur', 'next']) {
      this.t.set(name, null);
    }
    return values;
  }

  /** Head to tail: start at the head, with 0 as the node before it. */
  forward(): number[] {
    this.t.note('Forward: start at the head, whose previous address is 0');
    return this.walk(NULL, this.head);
  }

  /** Tail to head: the same walk, started from the other end. */
  backward(): number[] {
    this.t.note('Backward: the same steps, starting at the tail with 0 as the node after it');
    return this.walk(NULL, this.tail);
  }

  /** Try to walk from one address alone. Its link mixes two unknown addresses. */
  start(address: number): void {
    if (address > this.capacity || !this.used[address]) {
      this.t.note(`Address ${address} holds no node`);
      return;
    }
    this.memory.mark(VALUE, address - 1, 'active');
    const link = this.memory.get(LINK, address - 1);
    const w = this.width;
    const pairs: string[] = [];
    for (let a = 0; a < 1 << w; a++) {
      const b = a ^ link;
      if (a <= b && pairs.length < 4) {
        pairs.push(`${binary(a, w)} xor ${binary(b, w)}`);
      }
    }
    this.t.set('link', `${binary(link, w)} = ` + pairs.join(' = '));
    this.t.note(
      `Only address ${address}: its link ${link} is prev xor next, one number for two unknowns, ` +
        'so neither neighbour can be found',
    );
    this.memory.mark(VALUE, address - 1, 'idle');
    this.t.set('link', null);
  }

  /** The values from head to tail, untraced. */
  toArray(): number[] {
    const values: number[] = [];
    let prev = NULL;
    let cur = this.head;
    while (cur !== NULL) {
      values.push(this.memory.value(VALUE, cur - 1));
      const ahead = prev ^ this.memory.value(LINK, cur - 1);
      prev = cur;
      cur = ahead;
    }
    return values;
  }
}

interface Input {
  capacity: number;
  addresses: number[];
  operations: [string, ...number[]][];
}

export function run(input: Input, t: Tracer): void {
  const items = new XorLinkedList(t, input.capacity, input.addresses);
  for (const operation of input.operations) {
    const name = operation[0];
    if (name === 'push_front') {
      items.pushFront(operation[1]);
    } else if (name === 'push_back') {
      items.pushBack(operation[1]);
    } else if (name === 'pop_front') {
      items.popFront();
    } else if (name === 'pop_back') {
      items.popBack();
    } else if (name === 'forward') {
      items.forward();
    } else if (name === 'backward') {
      items.backward();
    } else if (name === 'start') {
      items.start(operation[1]);
    } else if (name === 'walk') {
      items.walk(operation[1], operation[2]);
    }
  }
}
