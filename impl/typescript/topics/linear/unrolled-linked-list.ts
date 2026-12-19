// Unrolled linked list: a linked list whose nodes each hold a small array of values. A full node
// splits in two when a value is inserted into it; a node less than half full after a deletion borrows
// from or merges with the next one.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/** A node's values as its note shows them. */
function spell(values: number[]): string {
  return values.map((value) => String(value)).join(' ');
}

/**
 * Nodes in a chain, each holding between capacity / 2 and capacity values in order.
 *
 * Only the last node may hold fewer. A node is drawn as its count, the number of values it holds,
 * with the values themselves in its note: the count is what a search reads to skip the node.
 */
export class UnrolledLinkedList {
  private readonly t: Tracer;
  private readonly capacity: number;
  private readonly half: number; // the fewest values a node other than the last should hold
  private readonly nodes: TracedNodes;
  private readonly values: number[][] = []; // values[node.id]: the array the node holds
  private head: TracedNode | null = null;
  size = 0;

  constructor(t: Tracer, capacity: number) {
    this.t = t;
    this.capacity = capacity;
    this.half = Math.floor(capacity / 2);
    this.nodes = t.nodes('list', 'list');
  }

  /** A new node holding `values`, not yet linked in. */
  private create(values: number[]): TracedNode {
    const node = this.nodes.create(values.length);
    this.values.push([...values]);
    node.note(spell(values));
    return node;
  }

  /** Replace the values `node` holds, and its count. */
  private store(node: TracedNode, values: number[]): void {
    this.values[node.id] = [...values];
    node.value = values.length;
    node.note(spell(values));
  }

  /**
   * The node that holds position `index`, the node before it, and the position inside it.
   *
   * Whole nodes are skipped by their counts: no value in them is read. An index equal to the
   * size finds the end of the last node.
   */
  private find(index: number): [TracedNode | null, TracedNode, number] {
    let before: TracedNode | null = null;
    let node = this.head!;
    this.nodes.pointer('cur', node);
    let count = node.value;
    while (index > count || (index === count && node.next !== null)) {
      index -= count;
      before = node;
      node = node.next!;
      this.nodes.pointer('cur', node);
      this.t.set('index', index);
      count = node.value;
    }
    return [before, node, index];
  }

  /** Put `value` in at position `index`, splitting the node first if it is full. */
  insert(index: number, value: number): void {
    this.t.set('index', index);
    if (this.head === null) {
      this.head = this.create([value]);
      this.nodes.pointer('head', this.head);
      this.size += 1;
      return;
    }
    let [, node, i] = this.find(index);
    if (this.values[node.id].length === this.capacity) {
      // Full: the upper half of its values moves to a new node after it.
      const full = this.values[node.id];
      const fresh = this.create(full.slice(this.half));
      fresh.next = node.next;
      node.next = fresh;
      this.store(node, full.slice(0, this.half));
      if (i > this.half) {
        node = fresh;
        i -= this.half;
        this.nodes.pointer('cur', node);
      }
    }
    const values = [...this.values[node.id]];
    values.splice(i, 0, value);
    this.store(node, values);
    this.size += 1;
    this.nodes.drop('cur');
  }

  /**
   * Take out the value at position `index`. A node left less than half full borrows a value from
   * the next node, or, if that one has none to spare, takes all of its values and frees it.
   */
  remove(index: number): number {
    this.t.set('index', index);
    const [before, node, i] = this.find(index);
    const values = [...this.values[node.id]];
    const value = values.splice(i, 1)[0];
    this.store(node, values);
    this.size -= 1;
    const following = node.next;
    if (values.length < this.half && following !== null) {
      const more = this.values[following.id];
      if (more.length > this.half) {
        // Borrow: the next node's first value moves to the end of this one.
        this.store(node, [...values, ...more.slice(0, 1)]);
        this.store(following, more.slice(1));
      } else {
        // Merge: both fit in one node.
        this.store(node, [...values, ...more]);
        node.next = following.next;
        this.nodes.free(following);
      }
    } else if (values.length === 0) {
      // The last node is empty: unlink it.
      if (before === null) {
        this.head = null;
        this.nodes.pointer('head', null);
      } else {
        before.next = null;
      }
      this.nodes.free(node);
    }
    this.nodes.drop('cur');
    return value;
  }

  /** The value at position `index`: skip whole nodes, then look inside one. */
  get(index: number): number {
    this.t.set('index', index);
    const [, node, i] = this.find(index);
    const value = this.values[node.id][i];
    this.nodes.drop('cur');
    return value;
  }

  /** Every value in order, untraced. */
  toArray(): number[] {
    const values: number[] = [];
    let node = this.head;
    while (node !== null) {
      values.push(...this.values[node.id]);
      node = node.next;
    }
    return values;
  }
}

export function run(input: { capacity: number; operations: [string, ...number[]][] }, t: Tracer): void {
  const items = new UnrolledLinkedList(t, input.capacity);
  t.set('size', 0);
  for (const operation of input.operations) {
    const name = operation[0];
    if (name === 'append') {
      items.insert(items.size, operation[1]);
    } else if (name === 'insert') {
      items.insert(Math.min(operation[1], items.size), operation[2]);
    } else if (name === 'remove') {
      if (operation[1] < items.size) {
        items.remove(operation[1]);
      }
    } else if (operation[1] < items.size) {
      const value = items.get(operation[1]);
      t.note(`Position ${operation[1]} holds ${value}`);
    }
    t.set('size', items.size);
  }
}
