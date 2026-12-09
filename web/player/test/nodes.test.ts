import { describe, expect, it } from 'vitest';

import { apply, emptyState, type NodesState } from '../src/model';
import type { TraceEvent } from '../src/trace';

function run(layout: string, events: Record<string, unknown>[]): NodesState {
  const state = emptyState();
  apply(state, { op: 'nodes.new', id: 'n', layout } as TraceEvent);
  for (const event of events) apply(state, { id: 'n', ...event } as unknown as TraceEvent);
  return state.structures.n as NodesState;
}

const add = (node: number, value: number) => ({ op: 'nodes.add', node, value, label: null });
const link = (node: number, field: string, to: number | null) => ({ op: 'nodes.link', node, field, to });

describe('list layout', () => {
  it('keeps appended nodes in order', () => {
    const s = run('list', [add(0, 5), add(1, 6), link(0, 'next', 1), add(2, 7), link(1, 'next', 2)]);
    expect(s.order).toEqual([0, 1, 2]);
    expect(s.nodes.map((node) => node.raised)).toEqual([false, false, false]);
  });

  it('puts a node pushed at the front before the old head', () => {
    const s = run('list', [add(0, 5), add(1, 6), link(0, 'next', 1), add(2, 4), link(2, 'next', 0)]);
    expect(s.order).toEqual([2, 0, 1]);
    expect(s.nodes.find((node) => node.id === 2)!.raised).toBe(false);
  });

  it('floats a node being inserted until the list links to it', () => {
    const before = [add(0, 1), add(1, 3), link(0, 'next', 1), add(2, 2), link(2, 'next', 1)];
    const half = run('list', before);
    expect(half.order).toEqual([0, 2, 1]);
    expect(half.nodes.find((node) => node.id === 2)!.raised).toBe(true);
    const done = run('list', [...before, link(0, 'next', 2)]);
    expect(done.nodes.find((node) => node.id === 2)!.raised).toBe(false);
  });

  it('leaves nodes where they are when links are reversed', () => {
    const s = run('list', [
      add(0, 1), add(1, 2), link(0, 'next', 1), add(2, 3), link(1, 'next', 2),
      link(0, 'next', null), link(1, 'next', 0), link(2, 'next', 1),
    ]);
    expect(s.order).toEqual([0, 1, 2]);
    expect(s.nodes.some((node) => node.raised)).toBe(false);
  });

  it('moves a node to its new place once the list is whole again', () => {
    const pointer = (name: string, node: number) => ({ op: 'nodes.pointer', name, node });
    const list = [add(0, 1), add(1, 2), link(0, 'next', 1), add(2, 3), link(1, 'next', 2), pointer('head', 0)];
    // Unlink the last node and relink it in front of the head.
    const moving = [...list, link(1, 'next', null), link(2, 'next', 0)];
    expect(run('list', moving).order).toEqual([0, 1, 2]);
    expect(run('list', [...moving, pointer('head', 2)]).order).toEqual([2, 0, 1]);
  });

  it('forgets a freed node, its links and pointers to it', () => {
    const s = run('list', [
      add(0, 1), add(1, 2), link(0, 'next', 1), { op: 'nodes.pointer', name: 'cur', node: 1 },
      link(0, 'next', null), { op: 'nodes.free', node: 1 },
    ]);
    expect(s.order).toEqual([0]);
    expect(s.pointers).toEqual([]);
    expect(s.extent.width).toBe(3);
  });
});

describe('tree layout', () => {
  it('places binary nodes in key order from left to right', () => {
    const s = run('tree', [
      add(0, 50), add(1, 30), link(0, 'left', 1), add(2, 70), link(0, 'right', 2),
      add(3, 40), link(1, 'right', 3), add(4, 60), link(2, 'left', 4),
    ]);
    const columns = [...s.nodes].sort((a, b) => a.x - b.x).map((node) => node.value);
    expect(columns).toEqual([30, 40, 50, 60, 70]);
    expect(s.nodes.map((node) => node.y)).toEqual([0, 1, 1, 2, 2]);
    expect(s.extent).toEqual({ width: 5, height: 3 });
  });

  it('centres a parent over children with other field names, ordered by name', () => {
    const s = run('tree', [add(0, 0), add(1, 1), add(2, 2), add(3, 3), link(0, 'c', 1), link(0, 'a', 2), link(0, 'b', 3)]);
    const x = (id: number) => s.nodes.find((node) => node.id === id)!.x;
    expect([x(2), x(3), x(1)]).toEqual([0, 1, 2]);
    expect(x(0)).toBe(1);
  });

  it('hangs children under parents when only parent links exist', () => {
    const s = run('tree', [add(0, 0), add(1, 1), add(2, 2), link(1, 'parent', 0), link(2, 'parent', 0)]);
    expect(s.nodes.map((node) => node.y)).toEqual([0, 1, 1]);
  });

  it('survives a cycle', () => {
    const s = run('tree', [add(0, 0), add(1, 1), link(0, 'left', 1), link(1, 'left', 0)]);
    expect(s.nodes.every((node) => Number.isFinite(node.x))).toBe(true);
  });
});

describe('notes', () => {
  it('shows a few characters beside a node until they are cleared', () => {
    const note = (node: number, text: string) => ({ op: 'nodes.note', node, text });
    const s = run('tree', [add(0, 5), note(0, 'h=1')]);
    expect(s.nodes[0].note).toBe('h=1');
    expect(run('tree', [add(0, 5), note(0, 'h=1'), note(0, '')]).nodes[0].note).toBeNull();
  });
});

describe('colours', () => {
  it('paints a node red or black until the paint is removed', () => {
    const colour = (node: number, name: string) => ({ op: 'nodes.colour', node, colour: name });
    expect(run('tree', [add(0, 5), colour(0, 'red')]).nodes[0].colour).toBe('red');
    expect(run('tree', [add(0, 5), colour(0, 'red'), colour(0, 'black')]).nodes[0].colour).toBe('black');
    expect(run('tree', [add(0, 5), colour(0, 'red'), colour(0, '')]).nodes[0].colour).toBeNull();
    expect(run('tree', [add(0, 5)]).nodes[0].colour).toBeNull();
  });
});

describe('nodes with several keys', () => {
  const addKeys = (node: number, keys: number[]) => ({ op: 'nodes.add', node, keys });
  const children = (node: number, ids: number[]) => ({ op: 'nodes.children', node, children: ids });

  it('holds keys in order and replaces them as a whole', () => {
    const s = run('tree', [addKeys(0, [10, 20]), { op: 'nodes.keys', node: 0, keys: [10, 15, 20] }]);
    expect(s.nodes[0].keys).toEqual([10, 15, 20]);
    expect(run('tree', [add(0, 5)]).nodes[0].keys).toBeNull();
  });

  it('hangs ordered children under their parent, which sits over their middle', () => {
    const s = run('tree', [addKeys(0, [20]), addKeys(1, [5, 10]), addKeys(2, [30, 40, 50]), children(0, [1, 2])]);
    const [parent, left, right] = s.nodes;
    expect(left.y).toBe(1);
    expect(right.y).toBe(1);
    expect(left.x).toBeLessThan(right.x);
    expect(parent.y).toBe(0);
    expect(parent.x).toBeCloseTo((left.x + right.x) / 2);
    // A node with more keys takes more room.
    const narrow = run('tree', [addKeys(0, [1]), addKeys(1, [2])]);
    const wide = run('tree', [addKeys(0, [1, 2, 3, 4]), addKeys(1, [5])]);
    expect(wide.nodes[1].x - wide.nodes[0].x).toBeGreaterThan(narrow.nodes[1].x - narrow.nodes[0].x);
  });

  it('replaces the children as a whole, and an empty list makes a leaf', () => {
    const s = run('tree', [addKeys(0, [20]), addKeys(1, [5]), addKeys(2, [30]), addKeys(3, [40]), children(0, [1, 2]), children(0, [1, 3])]);
    expect(s.nodes[0].links).toEqual({ 0: 1, 1: 3 });
    const leaf = run('tree', [addKeys(0, [20]), addKeys(1, [5]), children(0, [1]), children(0, [])]);
    expect(leaf.nodes[0].links).toEqual({});
  });
});

describe('a ring known by its tail', () => {
  const pointer = (name: string, node: number | null) => ({ op: 'nodes.pointer', name, node });
  const ringOfThree = [
    add(0, 1), link(0, 'next', 0), pointer('tail', 0),
    add(1, 2), link(1, 'next', 0), link(0, 'next', 1), pointer('tail', 1),
    add(2, 3), link(2, 'next', 0), link(1, 'next', 2), pointer('tail', 2),
  ];

  it('is drawn from the head round to the tail', () => {
    expect(run('list', ringOfThree).order).toEqual([0, 1, 2]);
  });

  it('turns when the tail moves on, although no link changes', () => {
    expect(run('list', [...ringOfThree, pointer('tail', 0)]).order).toEqual([1, 2, 0]);
  });

  it('puts a node pushed at the front after the tail, at the start of the row', () => {
    const s = run('list', [...ringOfThree, add(3, 0), link(3, 'next', 0), link(2, 'next', 3)]);
    expect(s.order).toEqual([3, 0, 1, 2]);
  });
});
