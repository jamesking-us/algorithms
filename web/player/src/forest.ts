// Where the nodes of a tree layout are drawn. Pure functions, so they can be tested.
//
// The model keeps a layout in columns (see ./nodes.ts); this one is in world units and knows how
// wide each node's label is, so that long labels push their neighbours apart instead of running
// into them. It also draws structures whose roots share subtrees (a persistent structure, with
// one root for each version) with every shared node once: the roots in a row on top, each level
// below ordered so that every version reads left to right, and nodes that would overlap moved
// just far enough apart. A plain tree of short labels comes out exactly as the model has it.

import { apply, emptyState } from './model';
import { KEY_COLUMNS, nodeText, type LinkedNode, type NodesState } from './nodes';
import type { TraceEvent } from './trace';

/** Width of one column of a tree, in world units. */
export const TREE_DX = 1.32;
/** Room left between neighbouring labels that are wider than their disc. */
const LABEL_GAP = 0.3;
/** Width of a character of a node label, in ems, a little generous so that labels never touch. */
const CHAR_EM = 0.64;

/** Fields that are not children in a tree. */
const NOT_A_CHILD = new Set(['parent', 'next', 'prev']);

/** How much a label of this length is shrunk to stay inside its disc: 1 up to two characters, less beyond. */
export function labelFit(length: number): number {
  if (length > 3) return Math.max(0.6, 3.3 / length);
  return length === 3 ? 0.86 : 1;
}

/** Whether a label is long enough to be drawn on a plate of its own, wider than the disc. */
export function onPlate(length: number): boolean {
  return length > 5;
}

/** The width a node needs in its level, in world units: a column, or more for a box of keys or a long label. */
export function slotWidth(node: LinkedNode): number {
  if (node.keys) return TREE_DX * Math.max(1, node.keys.length * KEY_COLUMNS + 0.5);
  const length = [...nodeText(node)].length;
  // A label is set at half a world unit times its fit; a plate adds half an em on each side.
  const width = 0.5 * labelFit(length) * (length * CHAR_EM + (onPlate(length) ? 1 : 0));
  return Math.max(TREE_DX, width + LABEL_GAP);
}

/** Width of a character of a note or of a link's name, in world units, and the share of a link's name that hangs over the box below. */
const SMALL_CHAR = 0.18;
const OVERHANG = 0.8;

/**
 * What boxes of keys need besides their own width, in world units: each has its note beside its top
 * corner, and between it and its parent is the name of the link, if the links have names.
 */
export function besideBox(s: NodesState): Map<number, number> {
  const beside = new Map<number, number>();
  const ask = (id: number, room: number) => room > 0 && beside.set(id, Math.max(room, beside.get(id) ?? 0));
  for (const node of s.nodes) {
    if (!node.keys) continue;
    const names = Object.keys(node.links).filter((field) => !NOT_A_CHILD.has(field) && field !== 'left' && field !== 'right' && !/^\d+$/.test(field));
    // A note alone has room over the gap between two boxes; it is the names of links that crowd it.
    for (const field of names) {
      const child = s.nodes.find((other) => other.id === node.links[field]);
      if (child?.keys) ask(child.id, SMALL_CHAR * Math.max([...(child.note ?? '')].length, field.length * OVERHANG));
    }
  }
  return beside;
}

/** The child ids of a node in drawing order, as the model orders them. Binary nodes keep a gap for a missing side. */
export function childIds(s: NodesState, node: LinkedNode, upward: boolean): { ids: (number | null)[]; binary: boolean } {
  if (upward) {
    return { ids: s.nodes.filter((other) => other.links.parent === node.id && other.id !== node.id).map((other) => other.id), binary: false };
  }
  const fields = Object.keys(node.links).filter((field) => !NOT_A_CHILD.has(field));
  if ((!node.keys || fields.length > 0) && fields.every((field) => field === 'left' || field === 'right')) {
    return { ids: [node.links.left ?? null, node.links.right ?? null], binary: true };
  }
  const numeric = fields.every((field) => /^\d+$/.test(field));
  fields.sort((a, b) => (numeric ? Number(a) - Number(b) : a < b ? -1 : a > b ? 1 : 0));
  return { ids: fields.map((field) => node.links[field]), binary: false };
}

export interface Forest {
  /** Each node's centre, in world units from an arbitrary origin, and its level (0 on top). */
  at: Map<number, { x: number; level: number }>;
  /** The left and right edges of everything drawn, and the number of levels. */
  left: number;
  right: number;
  levels: number;
  /** Whether some node has more than one parent, so the picture is not a tree. */
  shared: boolean;
}

/**
 * Positions for `items` in this order, as close as can be to `desired`, with neighbours at
 * least `gaps[k]` apart (between item k and k + 1). Least squares by pooling adjacent violators.
 */
export function separate(desired: number[], gaps: number[]): number[] {
  const n = desired.length;
  const offset: number[] = [];
  let sum = 0;
  for (let k = 0; k < n; k++) {
    offset.push(sum);
    sum += gaps[k] ?? 0;
  }
  // With y = x - offset the gaps become y non-decreasing: an isotonic regression of desired - offset.
  const blocks: { mean: number; count: number }[] = [];
  for (let k = 0; k < n; k++) {
    blocks.push({ mean: desired[k] - offset[k], count: 1 });
    while (blocks.length > 1 && blocks[blocks.length - 2].mean > blocks[blocks.length - 1].mean) {
      const b = blocks.pop()!;
      const a = blocks.pop()!;
      blocks.push({ mean: (a.mean * a.count + b.mean * b.count) / (a.count + b.count), count: a.count + b.count });
    }
  }
  const out: number[] = [];
  for (const block of blocks) for (let j = 0; j < block.count; j++) out.push(block.mean + offset[out.length]);
  return out;
}

/** Merge orders that mostly agree into one, keeping each where they agree and first appearance where they do not. */
export function mergeOrders(orders: number[][]): number[] {
  const first = new Map<number, number>();
  const after = new Map<number, Set<number>>();
  let seen = 0;
  for (const order of orders) {
    order.forEach((id, k) => {
      if (!first.has(id)) first.set(id, seen++);
      if (!after.has(id)) after.set(id, new Set());
      if (k > 0 && order[k - 1] !== id) after.get(id)!.add(order[k - 1]);
    });
  }
  const remaining = [...first.keys()].sort((a, b) => first.get(a)! - first.get(b)!);
  const done = new Set<number>();
  const out: number[] = [];
  while (remaining.length) {
    // The first in order of appearance whose predecessors are all placed, or else, on a cycle, simply the first.
    let pick = remaining.findIndex((id) => [...after.get(id)!].every((before) => done.has(before)));
    if (pick < 0) pick = 0;
    const [id] = remaining.splice(pick, 1);
    done.add(id);
    out.push(id);
  }
  return out;
}

/** Lay out a tree, or a forest whose trees share nodes, in world units. `width` gives each node's slot width. */
export function layoutForest(s: NodesState, width: (node: LinkedNode) => number = slotWidth): Forest {
  const at = new Map<number, { x: number; level: number }>();
  if (s.nodes.length === 0) return { at, left: 0, right: 0, levels: 0, shared: false };
  const upward = s.nodes.every((node) => Object.keys(node.links).every((field) => field === 'parent'));
  const byId = new Map(s.nodes.map((node) => [node.id, node]));
  const beside = besideBox(s);
  const wide = (node: LinkedNode): number => width(node) + (beside.get(node.id) ?? 0);
  const kids = new Map<number, { ids: (number | null)[]; binary: boolean }>();
  const parents = new Map<number, Set<number>>();
  for (const node of s.nodes) {
    const { ids, binary } = childIds(s, node, upward);
    const real = ids.map((id) => (id !== null && id !== node.id && byId.has(id) ? id : null));
    kids.set(node.id, { ids: real, binary });
    for (const id of real) if (id !== null) (parents.get(id) ?? parents.set(id, new Set()).get(id)!).add(node.id);
  }
  const shared = [...parents.values()].some((set) => set.size > 1);

  // Roots: the one the `root` pointer names first, then in order of creation, as the model has them.
  const rootPointer = s.pointers.find((pointer) => pointer.name === 'root')?.node;
  const roots = s.nodes.filter((node) => !parents.has(node.id)).map((node) => node.id);
  roots.sort((a, b) => Number(b === rootPointer) - Number(a === rootPointer) || a - b);

  // Levels: a node sits one below the lowest of its parents, so every link runs downwards.
  // A tree is laid out by the walk below; nodes on a cycle with no way in become roots.
  const level = new Map<number, number>();
  const sequences: number[][] = [];
  const reached = new Set<number>();
  const walk = (root: number): void => {
    const visiting = new Set<number>();
    const sequence: number[] = [];
    const visit = (id: number, depth: number): void => {
      visiting.add(id);
      reached.add(id);
      level.set(id, Math.max(level.get(id) ?? 0, depth));
      const { ids, binary } = kids.get(id)!;
      const next = (child: number | null): number | null => (child !== null && !visiting.has(child) && (shared || !slottedOrPlaced(child)) ? child : null);
      if (binary) {
        const left = next(ids[0]);
        if (left !== null) visit(left, depth + 1);
        sequence.push(id);
        const right = next(ids[1]);
        if (right !== null) visit(right, depth + 1);
        return;
      }
      let any = false;
      for (const child of ids) {
        const c = next(child);
        if (c === null) continue;
        visit(c, depth + 1);
        any = true;
      }
      if (!any) sequence.push(id);
    };
    visit(root, 0);
    sequences.push(sequence);
  };
  // In a tree each node is placed by the first walk that reaches it, as in the model.
  const slottedOrPlaced = (id: number): boolean => reached.has(id);
  for (const root of roots) walk(root);
  for (const node of s.nodes) if (!reached.has(node.id)) walk(node.id);
  if (shared) {
    // A node reached along paths of different lengths goes below the deepest of its parents.
    for (let round = 0, moved = true; moved && round < s.nodes.length; round++) {
      moved = false;
      for (const [id, { ids }] of kids) {
        for (const child of ids) {
          if (child === null || (level.get(child) ?? 0) > (level.get(id) ?? 0)) continue;
          level.set(child, (level.get(id) ?? 0) + 1);
          moved = true;
        }
      }
    }
  }

  // Columns: one order of all slotted nodes that keeps every root's own order where they agree.
  const order = shared ? mergeOrders(sequences) : sequences.flat();
  const slotX = new Map<number, number>();
  let edge = 0;
  for (const id of order) {
    const w = wide(byId.get(id)!);
    slotX.set(id, edge + w / 2);
    edge += w;
  }
  const rank = new Map(order.map((id, k) => [id, k]));

  // From the bottom level up: a node with its own column stands there, any other is centred over
  // its first and last child; then the nodes of the level are moved apart where they would overlap.
  const levels = Math.max(...level.values()) + 1;
  const byLevel: number[][] = Array.from({ length: levels }, () => []);
  for (const [id, l] of level) byLevel[l].push(id);
  const x = new Map<number, number>();
  for (let l = levels - 1; l >= 0; l--) {
    const ids = byLevel[l];
    const desired = new Map<number, number>();
    for (const id of ids) {
      if (slotX.has(id) && (kids.get(id)!.binary || !kids.get(id)!.ids.some((c) => c !== null && x.has(c)))) {
        desired.set(id, slotX.get(id)!);
        continue;
      }
      const placed = kids.get(id)!.ids.filter((c): c is number => c !== null && x.has(c)).map((c) => x.get(c)!);
      desired.set(id, placed.length ? (placed[0] + placed[placed.length - 1]) / 2 : slotX.get(id) ?? 0);
    }
    ids.sort((a, b) => desired.get(a)! - desired.get(b)! || (rank.get(a) ?? 0) - (rank.get(b) ?? 0) || a - b);
    const widths = ids.map((id) => wide(byId.get(id)!));
    const gaps = widths.slice(1).map((w, k) => (widths[k] + w) / 2);
    const placed = separate(ids.map((id) => desired.get(id)!), gaps);
    ids.forEach((id, k) => x.set(id, placed[k]));
  }

  let left = Infinity;
  let right = -Infinity;
  for (const node of s.nodes) {
    const centre = x.get(node.id) ?? 0;
    const w = wide(node);
    left = Math.min(left, centre - w / 2);
    right = Math.max(right, centre + w / 2);
    at.set(node.id, { x: centre, level: level.get(node.id) ?? 0 });
  }
  return { at, left, right, levels, shared };
}

/**
 * For each tree in a trace, the widest and deepest its layout ever gets, found by playing the
 * trace through once. The view sizes its frame from these, so the frame never changes while the
 * trace plays and nothing has to be laid out again.
 */
export function treeFrames(events: readonly TraceEvent[]): Map<string, { width: number; levels: number }> {
  const frames = new Map<string, { width: number; levels: number }>();
  const state = emptyState();
  for (const event of events) {
    apply(state, event);
    if (!event.op.startsWith('nodes.')) continue;
    const s = state.structures[event.id];
    if (s?.kind !== 'nodes' || s.layout !== 'tree') continue;
    const forest = layoutForest(s);
    const frame = frames.get(s.id) ?? { width: 0, levels: 0 };
    frame.width = Math.max(frame.width, forest.right - forest.left);
    frame.levels = Math.max(frame.levels, forest.levels);
    frames.set(s.id, frame);
  }
  return frames;
}

/** Letters in the longest name of a node drawn on a plate, and in the longest name of a link between discs, that a trace writes on a tree; 0 for none. */
export interface Names {
  node: number;
  link: number;
}
export const NO_NAMES: Names = { node: 0, link: 0 };

/** The longest names that a trace writes on a tree. */
export function longestNames(events: readonly TraceEvent[], id: string): Names {
  const state = emptyState();
  const longest = { ...NO_NAMES };
  for (const event of events) {
    apply(state, event);
    if (event.id !== id || !event.op.startsWith('nodes.')) continue;
    const s = state.structures[id];
    if (s?.kind !== 'nodes' || s.layout !== 'tree') continue;
    const node = s.nodes.find((other) => other.id === event.node) ?? s.nodes[s.nodes.length - 1];
    if (!node) continue;
    const length = node.keys ? 0 : [...nodeText(node)].length;
    if (onPlate(length)) longest.node = Math.max(longest.node, length);
    // Between boxes the layout itself leaves room for the names (see besideBox).
    if (node.keys) continue;
    for (const field of Object.keys(node.links)) {
      if (!NOT_A_CHILD.has(field) && field !== 'left' && field !== 'right' && field.length >= WORDY) longest.link = Math.max(longest.link, field.length);
    }
  }
  return longest;
}

/** A link's name of this many letters is a word; a shorter one is a number or a letter, which has room beside the link. */
const WORDY = 5;
/** A tree spread out further than this no longer looks like one. */
const SPREAD = 3;

/** How many times wider to draw a tree at `unit` pixels per world unit, so that its longest names stand clear, with room for `most` times. */
export function spreadOf(longest: Names, unit: number, most: number): number {
  // Sizes follow .ap-node and .ap-weight in player.css; the names of two links side by side are half a level apart as well.
  const node = longest.node ? Math.max(8, 0.5 * labelFit(longest.node) * unit) * (longest.node * 0.6 + 1) + 5 : 0;
  const link = longest.link ? Math.max(10, 0.32 * unit) * longest.link * 0.56 + 5 : 0;
  const slot = Math.max(TREE_DX, longest.node ? 0.5 * labelFit(longest.node) * (longest.node * CHAR_EM + 1) + LABEL_GAP : 0) * unit;
  return Math.max(1, Math.min(SPREAD, most, Math.max(node, link) / slot));
}
