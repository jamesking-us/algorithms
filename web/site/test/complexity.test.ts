import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { expect, test } from 'vitest';

import { shapeOf, textbookCurves } from '../src/lib/complexity';

const log = Math.log2;

test.each<[string, (n: number) => number]>([
  ['O(1)', () => 1],
  ['O(n)', (n) => n],
  ['O(log n)', log],
  ['O(log₂ n)', log],
  ['O(n log n)', (n) => n * log(n)],
  ['O(n log² n)', (n) => n * log(n) ** 2],
  ['O(log log n)', (n) => log(log(n))],
  ['O(n log log n)', (n) => n * log(log(n))],
  ['O(n²)', (n) => n * n],
  ['O(n^2)', (n) => n * n],
  ['O(n³)', (n) => n ** 3],
  ['O(n^1.5)', (n) => n ** 1.5],
  ['O(√n)', Math.sqrt],
  ['O(n√n)', (n) => n * Math.sqrt(n)],
  ['O((n + 1)²)', (n) => (n + 1) ** 2],
  ['O(n + n log n)', (n) => n + n * log(n)],
  ['O(log n) expected', log],
  ['O(log n) amortized', log],
])('%s is read', (text, law) => {
  const f = shapeOf(text)!;
  expect(f).not.toBeNull();
  for (const n of [16, 100, 4096]) expect(f(n)).toBeCloseTo(law(n), 6);
});

test.each([
  'unknown', '', 'n²', 'O()', 'O(n', 'O(n))', 'O(n +)', 'O(n + k)', 'O(n · m)', 'O(nm)', 'O(log i)', 'O(2ⁿ)', 'O(2^n)', 'O(n!)', 'O(n / m)',
  'O(V + E)', 'O(cells)', 'O(d(n + b))', 'O(n) per step', 'O(1) to add', 'O(n) to add, O(n·m) to multiply', 'Ω(n²/2^p) for p gap passes', 'O(n^k)', 'O(log)', 'Θ(n)',
])('"%s" is refused', (text) => {
  expect(shapeOf(text)).toBeNull();
});

test('other letters are read when they are said to grow with n', () => {
  expect(shapeOf('O(n + k)', ['n', 'k'])!(10)).toBe(20);
  expect(shapeOf('O(n · m)', ['n', 'm'])!(10)).toBe(100);
  expect(shapeOf('O(nm)', ['n', 'm'])!(10)).toBe(100);
});

test('curves meet the last count, and a bound stated twice is drawn once', () => {
  const curves = textbookCurves({ best: 'O(n)', average: 'O(n²)', worst: 'O(n²)', space: 'O(1)' }, { n: 100, count: 2500 });
  expect(curves.map((c) => [c.text, c.cases])).toEqual([['O(n)', ['best']], ['O(n²)', ['average', 'worst']]]);
  expect(curves.map((c) => c.at!(100))).toEqual([2500, 2500]);
  expect(curves[0].at!(50)).toBe(1250);
  expect(curves[1].at!(50)).toBe(625);
});

test('a cost for one of n things is taken n times', () => {
  const [curve] = textbookCurves({ worst: 'O(n)' }, { n: 10, count: 100 }, { repeated: true });
  expect(curve.at!(5)).toBe(25);
});

test('no curve where there is nothing to read or nothing to meet', () => {
  expect(textbookCurves({ average: 'unknown' }, { n: 10, count: 5 })[0].at).toBeNull();
  expect(textbookCurves({ best: 'O(n)' }, { n: 10, count: 0 })[0].at).toBeNull();
});

test('every complexity in the lab’s groups is read or refused without a mistake', () => {
  const catalog = join(__dirname, '..', '..', '..', 'catalog');
  for (const { topics } of JSON.parse(readFileSync(join(catalog, 'lab.json'), 'utf-8'))) {
    for (const id of topics) {
      const { complexity } = JSON.parse(readFileSync(join(catalog, id, 'topic.json'), 'utf-8'));
      for (const curve of textbookCurves(complexity, { n: 256, count: 1000 })) {
        if (curve.at) for (const n of [8, 32, 256]) expect(Number.isFinite(curve.at(n)), `${id}: ${curve.text}`).toBe(true);
      }
    }
  }
});
