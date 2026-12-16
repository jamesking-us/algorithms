import { describe, expect, it } from 'vitest';
import { clampSplit, splitAt, SPLIT_MAX, SPLIT_MIN } from '../src/split';

describe('the divider between the stage and the source', () => {
  it('keeps the source panel between its narrowest and its widest', () => {
    expect(clampSplit(42)).toBe(42);
    expect(clampSplit(5)).toBe(SPLIT_MIN);
    expect(clampSplit(95)).toBe(SPLIT_MAX);
    expect(clampSplit('55.26')).toBe(55.3);
  });

  it('ignores anything that is not a number', () => {
    for (const value of [null, undefined, '', '  ', 'wide', NaN, Infinity, {}]) expect(clampSplit(value)).toBeNull();
  });

  it('gives the source everything to the right of the pointer', () => {
    // A player from x = 100 to x = 1100: the pointer at 600 leaves half of it for the source.
    expect(splitAt(100, 1000, 600)).toBe(50);
    expect(splitAt(100, 1000, 800)).toBe(30);
    expect(splitAt(100, 1000, 1090)).toBe(SPLIT_MIN);
    expect(splitAt(100, 1000, 0)).toBe(SPLIT_MAX);
    expect(splitAt(100, 0, 600)).toBeNull();
  });
});
