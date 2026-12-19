import { describe, expect, it } from 'vitest';

import { nameLayout } from '../src/labelfit';
import { collapsed } from '../src/plane';

describe('nameLayout', () => {
  it('sets short names as they are', () => {
    expect(nameLayout('k12')).toEqual({ fit: 1, wrap: false });
    expect(nameLayout('rock')).toEqual({ fit: 1, wrap: false });
    expect(nameLayout('pruned')).toEqual({ fit: 1, wrap: false });
  });

  it('shrinks a name a little longer than the room, on one line', () => {
    const layout = nameLayout('scissors');
    expect(layout.wrap).toBe(false);
    expect(layout.fit).toBeCloseTo(0.75);
  });

  it('puts a long name on two lines, at full size where it breaks at a hyphen or space', () => {
    expect(nameLayout('read-excl')).toEqual({ fit: 1, wrap: true });
    expect(nameLayout('write back')).toEqual({ fit: 1, wrap: true });
  });

  it('shrinks a long word without a break only as far as two lines need, and never below 0.7', () => {
    const ten = nameLayout('invalidate');
    expect(ten.wrap).toBe(true);
    expect(ten.fit).toBe(1);
    const long = nameLayout('incomprehensible');
    expect(long.wrap).toBe(true);
    expect(long.fit).toBeCloseTo(0.75);
    expect(nameLayout('a'.repeat(40)).fit).toBe(0.7);
  });
});

describe('collapsed', () => {
  it('tells a path of one point, or of points that coincide, from one with length', () => {
    expect(collapsed([[2, 3]])).toBe(true);
    expect(collapsed([[2, 3], [2, 3], [2, 3]])).toBe(true);
    expect(collapsed([[2, 3], [2, 3.5]])).toBe(false);
    expect(collapsed([])).toBe(false);
  });
});
