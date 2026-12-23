import { describe, expect, it } from 'vitest';

import { arrange, balance, columnsOf, densities, fairShares, groupings, MARGIN, splits, VIEW_GAP, fill } from '../src/layout';

const STAGE = { width: 826, height: 464 };

/** Pixels per world unit a single view gets when everything shares one scale, as the stage always did. */
function uniform(sizes: { width: number; height: number }[], split: number[]): number {
  const a = arrange(sizes, columnsOf(split));
  return Math.min(STAGE.width / a.width, STAGE.height / a.height) / MARGIN;
}

describe('splits and arrange', () => {
  it('lists every way of cutting views into columns', () => {
    expect(splits(3)).toEqual([[3], [1, 2], [1, 1, 1], [2, 1]]);
  });

  it('stacks views in columns, centred', () => {
    const a = arrange([{ width: 4, height: 2 }, { width: 2, height: 2 }], [[0, 1]]);
    expect(a.width).toBe(4);
    expect(a.height).toBeCloseTo(4 + VIEW_GAP);
    expect(a.positions[0].x).toBe(0);
    expect(a.positions[0].y).toBeGreaterThan(a.positions[1].y);
  });
});

describe('groupings', () => {
  it('puts views in columns in every way that keeps each column in the order they were made', () => {
    const all = groupings(3);
    expect(all.slice(0, 4)).toEqual(splits(3).map(columnsOf));
    expect(all).toContainEqual([[0, 2], [1]]);
    expect(all).toHaveLength(5);
    expect(groupings(5)).toHaveLength(52);
  });
});

describe('balance', () => {
  it('may set a small view under another to give a tall one a column of its own', () => {
    // A strip of text, a tall table and a small tree: the table is best alone in a column.
    const sizes = [{ width: 10, height: 2.5 }, { width: 14, height: 15 }, { width: 6, height: 4 }];
    const plan = balance(sizes, [28, 32, 28], STAGE, [0.5, 0.5, 1]);
    expect(plan.columns).toEqual([[0, 2], [1]]);
  });

  it('leaves a single view at scale 1 and fills the stage as before', () => {
    for (const need of [5, 30, 300]) {
      const plan = balance([{ width: 20, height: 10 }], [need], STAGE);
      expect(plan.scales).toEqual([1]);
      expect(plan.density).toBeCloseTo(uniform([{ width: 20, height: 10 }], [1]), 3);
    }
  });

  it('keeps one scale when every view reads well at it', () => {
    const sizes = [{ width: 8, height: 4 }, { width: 6, height: 3 }];
    const plan = balance(sizes, [20, 20], STAGE);
    expect(plan.scales).toEqual([1, 1]);
  });

  it('magnifies a small table beside a big graph until its text can be read', () => {
    const sizes = [{ width: 18, height: 10.5 }, { width: 7, height: 8 }];
    const before = uniform(sizes, [1, 1]);
    expect(before).toBeLessThan(32);
    const plan = balance(sizes, [26, 32], STAGE);
    const table = plan.density * plan.scales[1];
    const graph = plan.density * plan.scales[0];
    expect(table).toBeGreaterThanOrEqual(32 - 1e-6);
    // The graph gives up some room, but not more than it has to.
    expect(graph).toBeLessThan(before);
    expect(graph).toBeGreaterThan(before * 0.6);
    // And the result fits the stage.
    const scaled = sizes.map((s, k) => ({ width: s.width * plan.scales[k] * plan.density, height: s.height * plan.scales[k] * plan.density }));
    const a = arrange(scaled, plan.columns, VIEW_GAP * plan.density);
    expect(a.width * MARGIN).toBeLessThanOrEqual(STAGE.width + 1e-6);
    expect(a.height * MARGIN).toBeLessThanOrEqual(STAGE.height + 1e-6);
  });

  it('when nothing can be read at full size, shrinks pictures faster than tables', () => {
    const sizes = [{ width: 20, height: 12 }, { width: 20, height: 12 }, { width: 4, height: 4 }];
    const plan = balance(sizes, [28, 28, 32], STAGE, [1, 1, 0.5]);
    const tree = plan.density * plan.scales[0];
    const table = plan.density * plan.scales[2];
    expect(tree).toBeLessThan(28);
    expect(table / 32).toBeGreaterThan(tree / 28);
  });

  it('does not let one tall picture shrink every other view below what can be read', () => {
    // A network 32 units high beside a table, a plane and a chart, as in magnitude pruning.
    const sizes = [{ width: 15.6, height: 32 }, { width: 10.5, height: 10.3 }, { width: 11, height: 8.5 }, { width: 11, height: 6.1 }];
    const readable = [30, 32, 32, 24];
    const yields = [1, 0.8, 0.6, 0.8];
    const plan = balance(sizes, readable, STAGE, yields);
    const table = plan.density * plan.scales[2];
    // Without a fair share the network alone pulls the table down to about half its readable density.
    expect(table).toBeGreaterThan(0.85 * 32);
    const scaled = sizes.map((s, k) => ({ width: s.width * plan.scales[k] * plan.density, height: s.height * plan.scales[k] * plan.density }));
    const a = arrange(scaled, plan.columns, VIEW_GAP * plan.density);
    expect(a.width * MARGIN).toBeLessThanOrEqual(STAGE.width + 1e-6);
    expect(a.height * MARGIN).toBeLessThanOrEqual(STAGE.height + 1e-6);
  });

  it('holds a picture to a fair share of the stage, but leaves tables their claim and never asks too little', () => {
    const sizes = [{ width: 15.6, height: 32 }, { width: 8, height: 6 }];
    const fair = fairShares(sizes, [30, 32], STAGE, [1, 0.6]);
    expect(fair[0]).toBeLessThan(30);
    expect(fair[0]).toBeGreaterThanOrEqual(0.4 * 30);
    expect(fair[1]).toBe(32);
    // A table too big for the stage on its own is asked for no more than fits.
    const big = fairShares([{ width: 40, height: 30 }, { width: 4, height: 4 }], [32, 32], STAGE, [0.6, 0.6]);
    expect(big[0]).toBeLessThan(32);
  });

  it('decides from sizes alone, so the same views always get the same layout', () => {
    const sizes = [{ width: 21.6, height: 12.6 }, { width: 7, height: 8 }, { width: 3, height: 5 }];
    expect(balance(sizes, [26, 32, 32], STAGE)).toEqual(balance(sizes, [26, 32, 32], STAGE));
  });
});

describe('fill', () => {
  const room = { width: 700, height: 420 };

  it('lets a view that reads badly grow into room beside it, and never past what reads well', () => {
    // A wide table sets the width of the column; the tree over it has room to either side.
    const sizes = [{ width: 12, height: 8 }, { width: 30, height: 6 }];
    const u = fill(sizes, [10, 20], [28, 28], [1, 0.6], [[0, 1]], room);
    expect(u[0]).toBeGreaterThan(20);
    expect(u[0]).toBeLessThanOrEqual(28);
    expect(u[1]).toBeGreaterThanOrEqual(20);
  });

  it('keeps one scale for views that were asked for the same', () => {
    const sizes = [{ width: 10, height: 8 }, { width: 20, height: 8 }];
    const u = fill(sizes, [10, 10], [28, 28], [1, 1], [[0, 1]], room);
    expect(u[0]).toBeGreaterThan(10);
    expect(u[1]).toBe(u[0]);
  });

  it('changes nothing when every view already reads well', () => {
    expect(fill([{ width: 5, height: 5 }], [40], [28], [1], [[0]], room)).toEqual([40]);
  });
});

describe('densities', () => {
  it('is continuous and never decreases as t grows', () => {
    const r = [20, 30];
    let last = densities(r, 0.01, [1, 0.5]);
    for (let t = 0.02; t < 60; t += 0.01) {
      const now = densities(r, t, [1, 0.5]);
      now.forEach((u, k) => expect(u).toBeGreaterThanOrEqual(last[k] - 1e-9));
      last = now;
    }
    expect(densities(r, 1)).toEqual(r);
  });
});
