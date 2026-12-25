import { describe, expect, test } from 'vitest';
import { pageShift } from '../src/keyboard';

const span = (top: number, height: number) => ({ top, bottom: top + height });
/** What Safari on an iPhone says is seen with its keyboard open, held upright and sideways. */
const UPRIGHT = span(0, 404);
const SIDEWAYS = span(0, 170);

describe('the page with a keyboard open', () => {
  const after = (bar: { top: number; bottom: number }, line: { top: number; bottom: number }, seen = UPRIGHT) => {
    const by = pageShift(bar, line, seen);
    return { by, bar: bar.top - by, top: line.top - by, bottom: line.bottom - by };
  };
  test('stays where it is when Run and the line are in sight', () => {
    expect(pageShift(span(100, 101), span(300, 24), UPRIGHT)).toBe(0);
  });
  test('moves up when the code is behind the keyboard, once', () => {
    const { by, bar, top, bottom } = after(span(410, 101), span(525, 20));
    expect(by).toBeGreaterThan(0);
    expect(bar).toBe(16);
    expect(bottom).toBeLessThan(404);
    expect(pageShift(span(bar, 101), { top, bottom }, UPRIGHT)).toBe(0);
  });
  test('moves up when only the line is', () => {
    const { bar, bottom } = after(span(150, 101), span(390, 20));
    expect(bar).toBeGreaterThanOrEqual(16);
    expect(bottom).toBeLessThanOrEqual(388);
  });
  test('moves down when Run has gone off the top', () => {
    expect(after(span(-29, 101), span(192, 20)).bar).toBe(16);
  });
  test('shows Run and the first line where the phone is held sideways', () => {
    const { bar, bottom } = after(span(187, 57), span(258, 20), SIDEWAYS);
    expect(bar).toBeGreaterThanOrEqual(0);
    expect(bottom).toBeLessThanOrEqual(154);
  });
  test('shows the line before Run where there is not room for both', () => {
    const { bar, top, bottom } = after(span(118, 57), span(314, 20), SIDEWAYS);
    expect(bar).toBeLessThan(0);
    expect(top).toBeGreaterThan(0);
    expect(bottom).toBeLessThanOrEqual(154);
  });
  test('counts from what is seen, wherever that is on the page', () => {
    expect(after(span(484, 101), span(660, 24), span(200, 404)).bar).toBe(216);
  });
});
