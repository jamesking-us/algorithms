import { describe, expect, test } from 'vitest';
import { pageShift } from '../src/keyboard';

const span = (top: number, height: number) => ({ top, bottom: top + height });
/** An iPhone held upright and sideways with its keyboard open. */
const UPRIGHT = span(0, 566);
const SIDEWAYS = span(0, 238);

describe('the page with a keyboard open', () => {
  const after = (bar: { top: number; bottom: number }, line: { top: number; bottom: number }, seen = UPRIGHT) => {
    const by = pageShift(bar, line, seen);
    return { by, bar: bar.top - by, top: line.top - by, bottom: line.bottom - by };
  };
  test('stays where it is when Run and the line are in sight', () => {
    expect(pageShift(span(100, 90), span(300, 24), UPRIGHT)).toBe(0);
  });
  test('moves up when the code is behind the keyboard', () => {
    const { by, bar, bottom } = after(span(484, 90), span(590, 24));
    expect(by).toBeGreaterThan(0);
    expect(bar).toBe(64);
    expect(bottom).toBeLessThan(454);
  });
  test('moves up when only the line is, under the buttons that float above the keyboard', () => {
    const { bar, bottom } = after(span(260, 90), span(500, 24));
    expect(bar).toBeGreaterThanOrEqual(64);
    expect(bottom).toBeLessThanOrEqual(454);
  });
  test('moves down when Run has gone off the top', () => {
    expect(after(span(-20, 90), span(120, 24)).bar).toBe(64);
  });
  test('shows the line before Run where there is not room for both', () => {
    const { top, bottom } = after(span(700, 70), span(960, 24), SIDEWAYS);
    expect(top).toBeGreaterThan(0);
    expect(bottom).toBeLessThan(170);
  });
  test('counts from what is seen when the page is held lower down', () => {
    expect(after(span(484, 90), span(660, 24), span(200, 566)).bar).toBe(264);
  });
});
