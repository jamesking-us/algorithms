// A persistent linked list: an update never changes a node. It copies the nodes from the head
// down to the change and shares everything after it, so every earlier version stays intact.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const REST = 'rest'; // the link from a node to the rest of its list

/** How many nodes come before position `index`, and so must be copied. */
function copying(index: number): string {
  if (index === 0) {
    return 'no node before it, so nothing to copy';
  }
  if (index === 1) {
    return 'copy the node before it';
  }
  return `copy the ${index} nodes before it`;
}

/**
 * Every version of a list of integers. A version is nothing but the node it starts at.
 *
 * Nodes are never changed once they are linked into a version. Setting, inserting or removing
 * at position i copies the i nodes before it and links the last copy to nodes that are
 * already there, which the new version then shares with the old one.
 */
export class PersistentList {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly heads: (TracedNode | null)[] = [];
  private marked: TracedNode[] = []; // nodes the last operation marked

  constructor(t: Tracer, values: number[]) {
    this.t = t;
    this.nodes = t.nodes('versions', 'tree');
    t.legend('frontier', 'New copy');
    t.legend('tree', 'Shared');
    let head: TracedNode | null = null;
    for (const value of [...values].reverse()) { // build from the back, each node in front of the last
      const node = this.nodes.create(value);
      if (head !== null) {
        node.setChild(REST, head);
      }
      head = node;
    }
    this.addVersion(head);
  }

  /** The number of versions. */
  count(): number {
    return this.heads.length;
  }

  /** The number of nodes in a version, untraced. */
  length(version: number): number {
    let count = 0;
    let node = this.heads[version];
    while (node !== null) {
      count += 1;
      node = node.child(REST);
    }
    return count;
  }

  /**
   * Copy the first `index` nodes of a version, linked in the same order.
   *
   * Returns the first copy, the last copy, and the old node at position `index`, where the
   * copying stopped.
   */
  private copyPrefix(version: number, index: number): [TracedNode | null, TracedNode | null, TracedNode | null] {
    this.clearMarks();
    let first: TracedNode | null = null;
    let last: TracedNode | null = null;
    let old = this.heads[version];
    this.nodes.pointer('old', old);
    for (let k = 0; k < index; k++) {
      const value = old!.value;
      const copy = this.nodes.create(value);
      this.mark(copy, 'frontier');
      if (last === null) {
        first = copy;
      } else {
        last.setChild(REST, copy);
      }
      last = copy;
      old = old!.child(REST);
      this.nodes.pointer('old', old);
    }
    return [first, last, old];
  }

  /** Link the copied nodes to `rest`, which the new version shares. Returns its first node. */
  private join(first: TracedNode | null, last: TracedNode | null, rest: TracedNode | null): TracedNode | null {
    this.nodes.drop('old');
    if (rest !== null) {
      this.mark(rest, 'tree');
    }
    if (last === null) {
      return rest;
    }
    if (rest !== null) {
      last.setChild(REST, rest);
    }
    return first;
  }

  /** A new version with position `index` holding `value`. Returns its number, or -1. */
  set(version: number, index: number, value: number): number {
    if (index >= this.length(version)) {
      this.t.note(`v${version} has no position ${index}`);
      return -1;
    }
    this.t.note(`Set position ${index} of v${version} to ${value}: ${copying(index)}`);
    let [first, last, old] = this.copyPrefix(version, index);
    const fresh = this.nodes.create(value);
    this.mark(fresh, 'frontier');
    if (last === null) {
      first = fresh;
    } else {
      last.setChild(REST, fresh);
    }
    return this.addVersion(this.join(first, fresh, old!.child(REST)));
  }

  /** A new version with `value` inserted before position `index`. Returns its number, or -1. */
  insert(version: number, index: number, value: number): number {
    if (index > this.length(version)) {
      this.t.note(`v${version} has no position ${index}`);
      return -1;
    }
    this.t.note(`Insert ${value} at position ${index} of v${version}: ${copying(index)}`);
    let [first, last, old] = this.copyPrefix(version, index);
    const fresh = this.nodes.create(value);
    this.mark(fresh, 'frontier');
    if (last === null) {
      first = fresh;
    } else {
      last.setChild(REST, fresh);
    }
    return this.addVersion(this.join(first, fresh, old));
  }

  /** A new version without position `index`. Returns its number, or -1. */
  remove(version: number, index: number): number {
    if (index >= this.length(version)) {
      this.t.note(`v${version} has no position ${index}`);
      return -1;
    }
    this.t.note(`Remove position ${index} of v${version}: ${copying(index)}`);
    const [first, last, old] = this.copyPrefix(version, index);
    return this.addVersion(this.join(first, last, old!.child(REST)));
  }

  /** The value at position `index` of a version: a walk from that version's first node. */
  get(version: number, index: number): number | null {
    this.clearMarks();
    let node = this.heads[version];
    this.nodes.pointer('cur', node);
    for (let k = 0; k < index; k++) {
      if (node === null) {
        break;
      }
      node = node.child(REST);
      this.nodes.pointer('cur', node);
    }
    if (node === null) {
      this.nodes.drop('cur');
      this.t.note(`v${version} has no position ${index}`);
      return null;
    }
    const value = node.value;
    this.mark(node, 'path');
    this.nodes.drop('cur');
    this.t.note(`Position ${index} of v${version} holds ${value}`);
    return value;
  }

  /** A version's values from the front, untraced. */
  values(version: number): number[] {
    const found: number[] = [];
    let node = this.heads[version];
    while (node !== null) {
      found.push(node.peek());
      node = node.child(REST);
    }
    return found;
  }

  private addVersion(head: TracedNode | null): number {
    const number = this.heads.length;
    this.heads.push(head);
    if (head !== null) {
      // Name the versions that start at this node beside it.
      const names: string[] = [];
      this.heads.forEach((other, v) => {
        if (other !== null && other.id === head.id) {
          names.push(`v${v}`);
        }
      });
      head.note(names.join(' '));
    }
    const shown = this.values(number).map((v) => String(v)).join(' ');
    this.t.set(`v${number}`, shown !== '' ? shown : 'empty');
    return number;
  }

  private mark(node: TracedNode, state: string): void {
    node.mark(state);
    this.marked.push(node);
  }

  private clearMarks(): void {
    for (const node of this.marked) {
      node.mark('idle');
    }
    this.marked = [];
  }
}

export function run(input: { values: number[]; operations: [string, ...number[]][] }, t: Tracer): void {
  const lists = new PersistentList(t, input.values);
  for (const operation of input.operations) {
    const name = operation[0];
    if (operation[1] >= lists.count()) {
      t.note(`There is no v${operation[1]}`);
    } else if (name === 'set') {
      lists.set(operation[1], operation[2], operation[3]);
    } else if (name === 'insert') {
      lists.insert(operation[1], operation[2], operation[3]);
    } else if (name === 'remove') {
      lists.remove(operation[1], operation[2]);
    } else if (name === 'push_front') {
      lists.insert(operation[1], 0, operation[2]);
    } else if (name === 'pop_front') {
      lists.remove(operation[1], 0);
    } else if (name === 'get') {
      lists.get(operation[1], operation[2]);
    }
  }
}
