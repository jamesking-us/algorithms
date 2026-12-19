// Hash array mapped trie: a persistent map. A key's hash is used two bits at a time, one pair per
// level of the tree, to choose one of four slots. A node stores only the children it has, in slot order,
// and a four-bit bitmap that says which slots those are: the child for a slot is found by counting the
// filled slots before it. Nodes are never changed. An insert copies the nodes on one path from the root
// and shares everything else, so an older version stays valid for as long as its root is kept.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const BITS = 2; // hash bits used per level
const FAN = 4; // slots per node: two bits choose one of four
const LEVELS = 4; // the 8-bit hash is used up after four levels
const BRANCH = 0; // the kinds of node
const LEAF = 1;
const CLASH = 2;

/**
 * The 32-bit FNV-1a hash of an ASCII string.
 * `Math.imul` multiplies modulo 2^32 and `>>> 0` reads the result as unsigned.
 */
function fnv1a(text: string): number {
  let h = 2166136261;
  for (const ch of text) {
    h = (h ^ ch.codePointAt(0)!) >>> 0;
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h;
}

/** The low eight bits of the hash: short, so that a path can be read and full collisions are easy to find. */
function shortHash(key: string): number {
  return fnv1a(key) % 256;
}

/** The two bits of the hash that choose a slot at this level: the lowest pair at the root. */
function slotOf(h: number, level: number): number {
  return (h >> (BITS * level)) % FAN;
}

/** How many bits are 1. */
function popcount(bits: number): number {
  let count = 0;
  while (bits > 0) {
    count += bits % 2;
    bits = Math.floor(bits / 2);
  }
  return count;
}

/** The bitmap as four digits, slot 0 on the left, in the order the children are drawn. */
function bitmapText(bitmap: number): string {
  let text = '';
  for (let slot = 0; slot < FAN; slot++) {
    text += ((bitmap >> slot) & 1) !== 0 ? '1' : '0';
  }
  return text;
}

/** The slots a hash chooses, level by level. */
function slotsText(h: number): string {
  return Array.from({ length: LEVELS }, (_, level) => String(slotOf(h, level))).join('-');
}

/** A map from short strings to integers, with every saved version still readable. */
export class Hamt {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly kind: number[] = []; // by node number
  private readonly bitmap: number[] = [];
  private readonly key: string[] = [];
  private marked: TracedNode[] = [];
  private readonly saved: TracedNode[] = []; // the roots of the versions that are kept
  private root: TracedNode;

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('trie', 'tree');
    this.root = this.branch(0, []);
    this.nodes.pointer('root', this.root);
  }

  private register(node: TracedNode, kind: number, bitmap: number, key: string): TracedNode {
    this.kind.push(kind);
    this.bitmap.push(bitmap);
    this.key.push(key);
    this.mark(node, 'frontier');
    return node;
  }

  /** A new node with a child for each 1 in the bitmap, in slot order. */
  private branch(bitmap: number, children: TracedNode[]): TracedNode {
    const node = this.nodes.create(bitmap, bitmapText(bitmap));
    node.setChildren(children);
    return this.register(node, BRANCH, bitmap, '');
  }

  private leaf(key: string, value: number): TracedNode {
    const node = this.nodes.create(value, key);
    node.note(String(value));
    return this.register(node, LEAF, 0, key);
  }

  /** A node for keys whose whole hashes are equal: a plain list, searched key by key. */
  private clash(entries: TracedNode[]): TracedNode {
    const node = this.nodes.create(0, 'same');
    node.setChildren(entries);
    return this.register(node, CLASH, 0, '');
  }

  // -- insert --------------------------------------------------------------------

  /** Make a new version in which the key maps to the value. The old root is untouched. */
  insert(key: string, value: number): void {
    this.clearMarks();
    const old = this.root;
    const firstNew = this.kind.length; // nodes numbered from here on are made by this insert
    this.root = this.put(old, key, value, shortHash(key), 0);
    this.nodes.pointer('root', this.root);
    this.release(old);
    if (this.saved.includes(old)) {
      for (const copy of [...this.marked]) {
        for (const child of copy.children()) {
          if (child.id < firstNew) {
            this.mark(child, 'tree'); // the old version has this subtree too
          }
        }
      }
    }
  }

  /** A copy of the branch `node`, which is at `level`, with the key added or replaced below it. */
  private put(node: TracedNode, key: string, value: number, h: number, level: number): TracedNode {
    const bitmap = this.bitmap[node.id];
    const bit = 1 << slotOf(h, level);
    const index = popcount(bitmap & (bit - 1)); // the filled slots before this one
    const children = node.children();
    if ((bitmap & bit) === 0) {
      children.splice(index, 0, this.leaf(key, value));
      return this.branch(bitmap | bit, children);
    }
    const child = children[index];
    if (this.kind[child.id] === BRANCH) {
      children[index] = this.put(child, key, value, h, level + 1);
    } else if (this.kind[child.id] === LEAF) {
      if (this.key[child.id] === key) {
        children[index] = this.leaf(key, value);
      } else {
        children[index] = this.split(child, this.leaf(key, value), level + 1);
      }
    } else {
      const entries = child.children().filter((entry) => this.key[entry.id] !== key);
      entries.push(this.leaf(key, value));
      children[index] = this.clash(entries);
    }
    return this.branch(bitmap, children);
  }

  /** A subtree for two leaves whose hashes agree on every level above `level`: branch until they part. */
  private split(old: TracedNode, fresh: TracedNode, level: number): TracedNode {
    if (level === LEVELS) {
      return this.clash([old, fresh]);
    }
    const a = slotOf(shortHash(this.key[old.id]), level);
    const b = slotOf(shortHash(this.key[fresh.id]), level);
    if (a === b) {
      return this.branch(1 << a, [this.split(old, fresh, level + 1)]);
    }
    return this.branch((1 << a) | (1 << b), a < b ? [old, fresh] : [fresh, old]);
  }

  // -- versions ------------------------------------------------------------------

  /** Keep the current version. Returns its number, counting from 1. */
  save(): number {
    this.saved.push(this.root);
    this.nodes.pointer(`v${this.saved.length}`, this.root);
    return this.saved.length;
  }

  private reach(node: TracedNode, live: boolean[]): void {
    if (!live[node.id]) {
      live[node.id] = true;
      for (const child of node.children()) {
        this.reach(child, live);
      }
    }
  }

  /** Free the nodes of a replaced root that no kept version and no newer root can reach. */
  private release(old: TracedNode): void {
    const live = new Array<boolean>(this.kind.length).fill(false);
    this.reach(this.root, live);
    for (const root of this.saved) {
      this.reach(root, live);
    }
    this.sweep(old, live);
  }

  private sweep(node: TracedNode, live: boolean[]): void {
    if (!live[node.id]) {
      live[node.id] = true; // freed: not to be visited again
      this.nodes.free(node);
      for (const child of node.children()) {
        this.sweep(child, live);
      }
    }
  }

  // -- lookup --------------------------------------------------------------------

  /** The value of the key in a saved version, or in the current one (version 0). null if it has none. */
  get(key: string, version: number = 0): number | null {
    this.clearMarks();
    const h = shortHash(key);
    let node = version === 0 ? this.root : this.saved[version - 1];
    let level = 0;
    while (this.kind[node.id] === BRANCH) {
      this.nodes.pointer('cur', node);
      const slot = slotOf(h, level);
      const bitmap = this.bitmap[node.id];
      const bit = 1 << slot;
      if ((bitmap & bit) === 0) {
        this.mark(node, 'target');
        this.t.note(`Slot ${slot} of bitmap ${bitmapText(bitmap)} is 0: no key whose hash goes this way is stored`);
        this.nodes.drop('cur');
        return null;
      }
      const index = popcount(bitmap & (bit - 1));
      this.t.note(`Slot ${slot} of bitmap ${bitmapText(bitmap)} is 1, with ${index} filled before it: follow child ${index}`);
      node = node.childAt(index);
      level += 1;
    }
    this.nodes.pointer('cur', node);
    const entries = this.kind[node.id] === LEAF ? [node] : node.children();
    let found: number | null = null;
    for (const entry of entries) {
      if (found === null && this.key[entry.id] === key) {
        this.mark(entry, 'path');
        found = entry.value;
      }
    }
    if (found === null) {
      this.mark(node, 'target');
      this.t.note(`The hash leads here, but the key stored here is not "${key}"`);
    }
    this.nodes.drop('cur');
    return found;
  }

  // -- marks ---------------------------------------------------------------------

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

type Operation = ['insert', string, number] | ['save'] | ['get', string] | ['get', string, number];

export function run(input: { operations: Operation[] }, t: Tracer): void {
  t.legend('frontier', 'New node');
  t.legend('tree', 'Shared with the saved version');
  t.legend('path', 'Found');
  t.legend('target', 'Miss decided here');
  const hamt = new Hamt(t);
  for (const operation of input.operations) {
    if (operation[0] === 'insert') {
      const [, key, value] = operation;
      t.note(`Insert "${key}" = ${value}. Its hash chooses slots ${slotsText(shortHash(key))}, one per level`);
      hamt.insert(key, value);
    } else if (operation[0] === 'save') {
      const version = hamt.save();
      t.note(`Keep this version as v${version}: from now on its nodes may be shared but never changed or freed`);
    } else if (operation[0] === 'get') {
      const key = operation[1];
      const version = operation.length > 2 ? operation[2]! : 0;
      const where = version > 0 ? `v${version}` : 'the current version';
      t.note(`Look up "${key}" in ${where}. Its hash chooses slots ${slotsText(shortHash(key))}`);
      const value = hamt.get(key, version);
      t.set(`"${key}" in ${where}`, value === null ? 'none' : value);
    }
  }
}
