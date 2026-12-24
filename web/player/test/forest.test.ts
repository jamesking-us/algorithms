// The tree layout in world units is checked against the model's layout in columns on every
// golden trace: a tree of short labels must come out exactly where the model puts it.

import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

import { besideBox, layoutForest, mergeOrders, separate, slotWidth, TREE_DX } from '../src/forest';
import { apply, emptyState } from '../src/model';
import { KEY_COLUMNS, type LinkedNode, type NodesState } from '../src/nodes';
import type { TraceEvent } from '../src/trace';

const CATALOG = join(__dirname, '..', '..', '..', 'catalog');

function goldens(dir: string): string[] {
  return readdirSync(dir).flatMap((name) => {
    const path = join(dir, name);
    if (statSync(path).isDirectory()) return goldens(path);
    return path.endsWith('.jsonl') ? [path] : [];
  });
}

/** Slot widths as the model's columns have them, whatever the labels. */
const columnsWide = (node: LinkedNode) => TREE_DX * (node.keys ? Math.max(1, node.keys.length * KEY_COLUMNS + 0.5) : 1);

/** Whether two nodes of one level overlap in the model's own layout, which this layout moves apart. */
function overlaps(s: NodesState): boolean {
  return s.nodes.some((a) => s.nodes.some((b) => a !== b && a.y === b.y && a.x <= b.x
    && (b.x - a.x) * TREE_DX < (columnsWide(a) + columnsWide(b)) / 2 - 1e-9));
}

function node(id: number, links: Record<string, number> = {}, label: string | null = null): LinkedNode {
  return { id, value: id, label, links, state: null, note: null, colour: null, keys: null, x: 0, y: 0, raised: false, linked: true, settled: false };
}

function tree(nodes: LinkedNode[], pointers: { name: string; node: number | null }[] = []): NodesState {
  return { kind: 'nodes', id: 't', layout: 'tree', nodes, order: nodes.map((n) => n.id), pointers, extent: { width: 1, height: 1 } };
}

describe('layoutForest', () => {
  it('puts every tree of every golden trace where the model does', () => {
    let checked = 0;
    for (const path of goldens(CATALOG)) {
      const text = readFileSync(path, 'utf-8');
      if (!text.includes('"tree"')) continue;
      const events: TraceEvent[] = text.split('\n').filter(Boolean).slice(1).map((line) => JSON.parse(line));
      const state = emptyState();
      for (const event of events) {
        apply(state, event);
        if (!event.op.startsWith('nodes.')) continue;
        const s = state.structures[event.id] as NodesState | undefined;
        if (!s || s.kind !== 'nodes' || s.layout !== 'tree') continue;
        const forest = layoutForest(s, columnsWide);
        // Boxes whose links have names stand further apart than the model's columns.
        if (forest.shared || overlaps(s) || besideBox(s).size > 0) continue;
        for (const n of s.nodes) {
          const at = forest.at.get(n.id)!;
          expect(at.level, `${path} ${event.op}`).toBe(n.y);
          expect(at.x, `${path} ${event.op}`).toBeCloseTo(n.x * TREE_DX + TREE_DX / 2, 6);
        }
        checked++;
      }
    }
    expect(checked).toBeGreaterThan(100);
  });

  it('leaves room between boxes for their notes and the names of their links', () => {
    const box = (id: number, links: Record<string, number> = {}) => ({ ...node(id, links), keys: [id], note: 'u=4' });
    const apart = (field: string) => {
      const { at } = layoutForest(tree([box(0, { a: 1, [field]: 2 }), box(1), box(2)]));
      return at.get(2)!.x - at.get(1)!.x;
    };
    expect(apart('summary')).toBeGreaterThan(apart('b') + 0.2);
    expect(besideBox(tree([box(0, { 0: 1, 1: 2 }), box(1), box(2)])).size).toBe(0);
  });

  it('gives long labels room, so siblings do not overlap', () => {
    const labels = ['parent(tom, Z1)', 'parent(ann, Z2)', 'x'];
    const s = tree([node(0, { 0: 1, 1: 2, 2: 3 }, 'goal'), node(1, {}, labels[0]), node(2, {}, labels[1]), node(3, {}, labels[2])]);
    const forest = layoutForest(s);
    const [a, b, c] = [1, 2, 3].map((id) => forest.at.get(id)!.x);
    expect(b - a).toBeGreaterThanOrEqual((slotWidth(s.nodes[1]) + slotWidth(s.nodes[2])) / 2 - 1e-9);
    expect(slotWidth(s.nodes[1])).toBeGreaterThan(2.5);
    expect(c - b).toBeGreaterThan(TREE_DX);
    expect(forest.at.get(0)!.x).toBeCloseTo((a + c) / 2);
  });

  it('draws nodes shared by several roots once, with the roots side by side on top', () => {
    // Two versions of a small tree: the second copies the root and the right child, and shares the left one.
    const s = tree([
      node(0, { left: 1, right: 2 }), node(1), node(2, { right: 3 }), node(3),
      node(4, { left: 1, right: 5 }), node(5, { right: 6 }), node(6),
    ]);
    const forest = layoutForest(s);
    expect(forest.shared).toBe(true);
    expect(forest.at.get(0)!.level).toBe(0);
    expect(forest.at.get(4)!.level).toBe(0);
    expect(forest.at.get(1)!.level).toBe(1);
    // Nodes on one level never overlap.
    for (let level = 0; level < forest.levels; level++) {
      const xs = [...forest.at.values()].filter((p) => p.level === level).map((p) => p.x).sort((p, q) => p - q);
      for (let k = 1; k < xs.length; k++) expect(xs[k] - xs[k - 1]).toBeGreaterThanOrEqual(TREE_DX - 1e-9);
    }
    // The older version stands left of the newer, and the shared child sits between their roots' far sides.
    expect(forest.at.get(0)!.x).toBeLessThan(forest.at.get(4)!.x);
    expect(forest.at.get(1)!.x).toBeLessThan(forest.at.get(2)!.x);
  });
});

describe('separate', () => {
  it('keeps positions that are far enough apart and spreads the rest evenly', () => {
    expect(separate([0, 5, 10], [1, 1])).toEqual([0, 5, 10]);
    expect(separate([0, 0], [2])).toEqual([-1, 1]);
    expect(separate([0, 0.5, 1], [1, 1])).toEqual([-0.5, 0.5, 1.5]);
  });
});

describe('mergeOrders', () => {
  it('keeps what the orders agree on', () => {
    expect(mergeOrders([[1, 2, 3, 4], [1, 2, 5, 4]])).toEqual([1, 2, 3, 5, 4]);
    expect(mergeOrders([[1, 2], [2, 1]])).toEqual([1, 2]);
  });
});
