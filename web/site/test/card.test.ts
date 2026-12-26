import { describe, expect, it } from 'vitest';

import { badges } from '../src/lib/badges';
import { HEIGHT, WIDTH, earnedLine, fit, layout, wrap, type Line, type Measure } from '../src/lib/card';
import { outline } from '../src/lib/catalog';
import { empty } from '../src/lib/progress';

/** Every letter as wide as six tenths of its size, which is wider than the site's font. */
const measure: Measure = (text, size) => [...text].length * size * 0.6;
const letters = (text: string) => [...text].length;

describe('wrapping text into lines', () => {
  it('fills each line and breaks between words', () => {
    expect(wrap('one two three four', 9, letters)).toEqual(['one two', 'three', 'four']);
    expect(wrap('one two', 7, letters)).toEqual(['one two']);
    expect(wrap('  one \n two ', 3, letters)).toEqual(['one', 'two']);
    expect(wrap('', 10, letters)).toEqual([]);
  });

  it('breaks a word that is wider than a line', () => {
    expect(wrap('a abcdefgh b', 3, letters)).toEqual(['a', 'abc', 'def', 'gh', 'b']);
    expect(wrap('abcdefgh b', 4, letters)).toEqual(['abcd', 'efgh', 'b']);
  });
});

describe('choosing a size', () => {
  const box = { width: 300, height: 100, leading: 1, sizes: [50, 40, 30, 20], weight: 700 };

  it('takes the largest at which the text fits', () => {
    expect(fit('Sorting', box, measure)).toEqual({ size: 50, lines: ['Sorting'] });
    expect(fit('Sorting and searching', box, measure)).toEqual({ size: 40, lines: ['Sorting and', 'searching'] });
  });

  it('goes smaller sooner than break a word', () => {
    expect(fit('Backpropagation', box, measure)).toEqual({ size: 30, lines: ['Backpropagation'] });
  });

  it('cuts what does not fit at the smallest', () => {
    const { size, lines } = fit('word '.repeat(60), box, measure);
    expect([size, lines.length]).toEqual([20, 5]);
    expect(lines[4]).toMatch(/…$/);
    for (const line of lines) expect(measure(line, size, 700)).toBeLessThanOrEqual(300);
  });
});

describe('the line that says who and when', () => {
  it('has the year, and the handle only of a reader who has one', () => {
    const at = new Date(2026, 11, 25, 12).getTime();
    expect(earnedLine(at, 'Patient Heap 4821')).toBe('Earned by Patient Heap 4821 on 25 December 2026');
    expect(earnedLine(at, null)).toBe('Earned on 25 December 2026');
  });
});

describe('the card', () => {
  const span = (line: Line) => {
    const width = measure(line.text, line.size, line.weight);
    return line.align === 'left' ? [line.x, line.x + width] : [line.x - width, line.x];
  };

  it('keeps every badge there is inside it, whole, with no two lines on one another', () => {
    const earned = 'Earned by Patient Heap 4821 on 25 December 2026';
    for (const { name, how } of badges(empty(), outline(), 0)) {
      for (const text of [{ name, how }, { name, how, earned }]) {
        const lines = layout(text, measure);
        const said = lines.map((line) => line.text).join(' ');
        for (const part of ['Visual Algorithms', 'Badge', name, how, 'visualalgorithms.org', ...('earned' in text ? [earned] : [])]) expect(said).toContain(part);
        for (const line of lines) {
          const [left, right] = span(line);
          expect(left, line.text).toBeGreaterThanOrEqual(60);
          expect(right, line.text).toBeLessThanOrEqual(WIDTH - 60);
          expect(line.y - line.size, line.text).toBeGreaterThan(0);
          expect(line.y, line.text).toBeLessThan(HEIGHT - 30);
        }
        for (const [k, a] of lines.entries()) {
          for (const b of lines.slice(k + 1)) {
            const apart = span(a)[1] < span(b)[0] || span(b)[1] < span(a)[0] || (a.y < b.y ? b.y - 0.75 * b.size >= a.y : a.y - 0.75 * a.size >= b.y);
            expect(apart, `"${a.text}" and "${b.text}"`).toBe(true);
          }
        }
      }
    }
  });

  it('sets a long name smaller than a short one', () => {
    const size = (name: string) => layout({ name, how: 'Pass one topic.' }, measure).find((line) => name.startsWith(line.text))!.size;
    expect(size('Course: Machine learning from the inside')).toBeLessThan(size('Sorting'));
  });
});
