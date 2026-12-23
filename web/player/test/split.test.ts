import { describe, expect, it } from 'vitest';
import { clampSplit, FIT_MAX, fitSplit, splitAt, SPLIT_MAX, SPLIT_MIN } from '../src/split';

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

  it('widens the source to its longest line, within limits, until the reader moves the divider', () => {
    // 900 pixels of code in a 2000-pixel player: 45 percent, rounded up so nothing is cut off.
    expect(fitSplit(900, 2000, 42)).toBe(45);
    expect(fitSplit(901, 2000, 42)).toBe(45.1);
    // Short code keeps the usual share; long code stops where the stage still has room.
    expect(fitSplit(300, 2000, 42)).toBe(42);
    expect(fitSplit(1900, 2000, 42)).toBe(FIT_MAX);
    expect(FIT_MAX).toBeLessThanOrEqual(SPLIT_MAX);
    // On a laptop the stage keeps 760 pixels, so the source gets less than its longest line asks for, or only its usual share.
    expect(fitSplit(1100, 1600, 42)).toBe(52.5);
    expect(fitSplit(1100, 1318, 42)).toBe(42.3);
    expect(fitSplit(1100, 1200, 42)).toBe(42);
    expect(fitSplit(900, 0, 42)).toBeNull();
    expect(fitSplit(NaN, 2000, 42)).toBeNull();
  });
});
