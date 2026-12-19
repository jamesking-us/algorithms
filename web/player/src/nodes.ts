// State and layout for linked nodes (linked lists and trees).
//
// Unlike arrays and graphs, the shape of a linked structure changes as the algorithm runs,
// so where each node is drawn is part of the state and is recomputed after every change.
// Positions are in abstract units: `x` counts columns from the left, `y` counts rows.

import { formatNumber } from './plane';
import type { TraceEvent } from './trace';

export interface LinkedNode {
  id: number;
  value: number;
  label: string | null;
  /** Field name to the id of the node it points to. Links to nothing are absent. */
  links: Record<string, number>;
  state: string | null;
  /** A few characters shown beside the node, or null. */
  note: string | null;
  /** Paint that belongs to the structure itself, as in a red-black tree, or null. */
  colour: 'red' | 'black' | null;
  /** The keys of a node that holds several in order, as in a B-tree, or null for a node with one value. */
  keys: number[] | null;
  x: number;
  y: number;
  /** List layout: drawn above the row, as a node not yet spliced into the list. */
  raised: boolean;
  /** Has taken part in any link, in either direction. */
  linked: boolean;
  /** Has been the target of a `next` link at some time. */
  settled: boolean;
}

export interface NodesState {
  kind: 'nodes';
  id: string;
  layout: 'list' | 'tree';
  /** Live nodes, in order of creation. */
  nodes: LinkedNode[];
  /** List layout: node ids from left to right. */
  order: number[];
  pointers: { name: string; node: number | null }[];
  /** The largest width and height the layout has needed so far. */
  extent: { width: number; height: number };
}

export function emptyNodes(id: string, layout: string): NodesState {
  return {
    kind: 'nodes',
    id,
    layout: layout === 'tree' ? 'tree' : 'list',
    nodes: [],
    order: [],
    pointers: [],
    extent: { width: 1, height: 1 },
  };
}

export function findNode(s: NodesState, id: number | null | undefined): LinkedNode | undefined {
  return id === null || id === undefined ? undefined : s.nodes.find((node) => node.id === id);
}

/** How a node is named in captions and panels. */
export function nodeText(node: LinkedNode | undefined): string {
  if (!node) return '?';
  if (node.keys) return `[${node.keys.join(', ')}]`;
  return node.label ?? formatNumber(node.value);
}

/** Columns that each key of a node with several keys takes up in a tree. */
export const KEY_COLUMNS = 0.62;

/** How many columns a node needs when nothing hangs under it. */
function columns(node: LinkedNode): number {
  return node.keys ? Math.max(1, node.keys.length * KEY_COLUMNS + 0.5) : 1;
}

/** Fields that are not children in a tree. */
const NOT_A_CHILD = new Set(['parent', 'next', 'prev']);

/** The child ids of a node in drawing order. Binary nodes keep a gap for a missing side. */
function children(s: NodesState, node: LinkedNode, upward: boolean): { ids: (number | null)[]; binary: boolean } {
  if (upward) {
    return { ids: s.nodes.filter((other) => other.links.parent === node.id && other.id !== node.id).map((other) => other.id), binary: false };
  }
  const fields = Object.keys(node.links).filter((field) => !NOT_A_CHILD.has(field));
  // A box of keys with no links yet could be a leaf of any kind of tree, so only its links can say it is binary.
  if ((!node.keys || fields.length > 0) && fields.every((field) => field === 'left' || field === 'right')) {
    return { ids: [node.links.left ?? null, node.links.right ?? null], binary: true };
  }
  const numeric = fields.every((field) => /^\d+$/.test(field));
  fields.sort((a, b) => (numeric ? Number(a) - Number(b) : a < b ? -1 : a > b ? 1 : 0));
  return { ids: fields.map((field) => node.links[field]), binary: false };
}

function layoutTree(s: NodesState): void {
  // A forest held together only by `parent` links (union-find) hangs children under parents.
  const upward = s.nodes.length > 0 && s.nodes.every((node) => Object.keys(node.links).every((field) => field === 'parent'));
  const byId = new Map(s.nodes.map((node) => [node.id, node]));
  const hasParent = new Set<number>();
  for (const node of s.nodes) {
    for (const id of children(s, node, upward).ids) if (id !== null) hasParent.add(id);
  }
  const placed = new Set<number>();
  let column = 0;
  let depthSeen = 0;

  const place = (node: LinkedNode, depth: number): void => {
    placed.add(node.id);
    node.y = depth;
    node.raised = false;
    depthSeen = Math.max(depthSeen, depth);
    const { ids, binary } = children(s, node, upward);
    const next = (id: number | null): LinkedNode | undefined => {
      const child = id === null ? undefined : byId.get(id);
      return child && !placed.has(child.id) ? child : undefined;
    };
    if (binary) {
      // In-order: every node gets its own column, so left-to-right order is key order.
      const left = next(ids[0]);
      if (left) place(left, depth + 1);
      const wide = columns(node);
      node.x = column + (wide - 1) / 2;
      column += wide;
      const right = next(ids[1]);
      if (right) place(right, depth + 1);
      return;
    }
    const xs: number[] = [];
    for (const id of ids) {
      const child = next(id);
      if (child) {
        place(child, depth + 1);
        xs.push(child.x);
      }
    }
    if (xs.length) {
      node.x = (xs[0] + xs[xs.length - 1]) / 2;
    } else {
      const wide = columns(node);
      node.x = column + (wide - 1) / 2;
      column += wide;
    }
  };

  const rootPointer = s.pointers.find((pointer) => pointer.name === 'root')?.node;
  const roots = s.nodes.filter((node) => !hasParent.has(node.id));
  roots.sort((a, b) => Number(b.id === rootPointer) - Number(a.id === rootPointer) || a.id - b.id);
  for (const root of roots) if (!placed.has(root.id)) place(root, 0);
  // Anything left is on a cycle with no way in; draw it rather than lose it.
  for (const node of s.nodes) if (!placed.has(node.id)) place(node, 0);

  s.extent.width = Math.max(s.extent.width, column);
  s.extent.height = Math.max(s.extent.height, depthSeen + 1);
}

/**
 * The nodes reached from `head` by following `next`, when that is the whole list:
 * every node that has ever been linked is on it, and it ends rather than loops.
 */
function chain(s: NodesState, byId: Map<number, LinkedNode>): number[] | null {
  const head = s.pointers.find((pointer) => pointer.name === 'head')?.node;
  if (head === null || head === undefined) return ring(s, byId);
  const seen = new Set<number>();
  for (let node = byId.get(head); node; node = node.links.next === undefined ? undefined : byId.get(node.links.next)) {
    if (seen.has(node.id)) return null;
    seen.add(node.id);
  }
  return seen.size === s.nodes.filter((node) => node.linked).length ? [...seen] : null;
}

/**
 * A circular list known by its `tail`: the nodes from the one after the tail round to the
 * tail itself, when that is the whole list. Drawn in that order, the row starts at the
 * head and the one long link runs from the last node back to the first.
 */
function ring(s: NodesState, byId: Map<number, LinkedNode>): number[] | null {
  const tail = s.pointers.find((pointer) => pointer.name === 'tail')?.node;
  const first = tail === null || tail === undefined ? undefined : byId.get(tail)?.links.next;
  if (first === undefined) return null;
  const seen = new Set<number>();
  let node = byId.get(first);
  while (node && !seen.has(node.id)) {
    seen.add(node.id);
    if (node.id === tail) break;
    node = node.links.next === undefined ? undefined : byId.get(node.links.next);
  }
  const closed = node !== undefined && node.id === tail;
  return closed && seen.size === s.nodes.filter((other) => other.linked).length ? [...seen] : null;
}

function layoutList(s: NodesState): void {
  const byId = new Map(s.nodes.map((node) => [node.id, node]));
  // Once the links describe one whole list again, draw it in that order. A node that was
  // moved (to the front of an LRU cache, say) slides to its new place when the move is done.
  const whole = chain(s, byId);
  if (whole) {
    const onChain = new Set(whole);
    let k = 0;
    s.order = s.order.map((id) => (onChain.has(id) ? whole[k++] : id));
  }
  s.order.forEach((id, k) => {
    const node = byId.get(id)!;
    const before = k > 0 ? byId.get(s.order[k - 1]) : undefined;
    const bypassed = before !== undefined && before.links.next !== undefined && before.links.next !== id;
    node.x = k;
    node.raised = !node.settled && bypassed;
    node.y = 0;
  });
  // One extra column for the "null" that ends the list.
  s.extent.width = Math.max(s.extent.width, s.order.length + 1);
}

function move(order: number[], id: number, beside: number, after: boolean): void {
  const from = order.indexOf(id);
  if (from >= 0) order.splice(from, 1);
  const at = order.indexOf(beside);
  order.splice(after ? at + 1 : at, 0, id);
}

/** Apply one `nodes.*` event (other than `nodes.new`) in place. Returns a counter to bump, if any. */
export function applyNodes(s: NodesState, e: TraceEvent): string | null {
  let counter: string | null = null;
  switch (e.op) {
    case 'nodes.add':
      s.nodes.push({
        id: e.node, value: e.value ?? 0, label: e.label ?? null, links: {}, state: null, note: null, colour: null,
        keys: Array.isArray(e.keys) ? [...e.keys] : null,
        x: 0, y: 0, raised: false, linked: false, settled: false,
      });
      s.order.push(e.node);
      counter = 'allocations';
      break;
    case 'nodes.read':
      return 'reads';
    case 'nodes.value': {
      const node = findNode(s, e.node);
      if (node) node.value = e.value;
      counter = 'writes';
      break;
    }
    case 'nodes.link': {
      const node = findNode(s, e.node);
      if (!node) break;
      counter = 'links';
      const to = findNode(s, e.to);
      if (!to) {
        delete node.links[e.field];
        break;
      }
      node.links[e.field] = to.id;
      if (s.layout === 'list' && to.id !== node.id && (e.field === 'next' || e.field === 'prev')) {
        // A node joining the list for the first time moves next to the node it is linked with.
        const forward = e.field === 'next';
        if (!node.linked) move(s.order, node.id, to.id, !forward);
        else if (!to.linked) move(s.order, to.id, node.id, forward);
      }
      node.linked = to.linked = true;
      if (e.field === 'next') to.settled = true;
      break;
    }
    case 'nodes.keys': {
      const node = findNode(s, e.node);
      if (node) node.keys = [...e.keys];
      counter = 'writes';
      break;
    }
    case 'nodes.children': {
      // The ordered children of a node, replaced as a whole. They are kept as links named 0, 1, 2…
      const node = findNode(s, e.node);
      if (!node) break;
      counter = 'links';
      for (const field of Object.keys(node.links)) if (/^\d+$/.test(field)) delete node.links[field];
      (e.children as (number | null)[]).forEach((id, at) => {
        const child = findNode(s, id);
        if (!child) return;
        node.links[String(at)] = child.id;
        node.linked = child.linked = true;
      });
      break;
    }
    case 'nodes.mark': {
      const node = findNode(s, e.node);
      if (node) node.state = e.state === 'idle' ? null : e.state;
      break;
    }
    case 'nodes.note': {
      const node = findNode(s, e.node);
      if (node) node.note = e.text === '' ? null : e.text;
      break;
    }
    case 'nodes.colour': {
      const node = findNode(s, e.node);
      if (node) node.colour = e.colour === 'red' || e.colour === 'black' ? e.colour : null;
      break;
    }
    case 'nodes.pointer': {
      const pointer = s.pointers.find((p) => p.name === e.name);
      if (pointer) pointer.node = e.node ?? null;
      else s.pointers.push({ name: e.name, node: e.node ?? null });
      break;
    }
    case 'nodes.drop':
      s.pointers = s.pointers.filter((p) => p.name !== e.name);
      break;
    case 'nodes.free':
      s.nodes = s.nodes.filter((node) => node.id !== e.node);
      s.order = s.order.filter((id) => id !== e.node);
      for (const node of s.nodes) {
        for (const field of Object.keys(node.links)) if (node.links[field] === e.node) delete node.links[field];
      }
      s.pointers = s.pointers.filter((p) => p.node !== e.node);
      counter = 'frees';
      break;
    default:
      return null;
  }
  if (s.layout === 'tree') layoutTree(s);
  else layoutList(s);
  return counter;
}
