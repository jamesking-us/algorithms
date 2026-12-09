import { expect, test } from 'vitest';

import { constant, describeFit, fit, ticks } from '../src/lib/growth';

const sizes = [8, 16, 32, 64, 128, 256];

test('exact laws are recognised', () => {
  expect(fit(sizes, sizes.map((n) => n - 1))!.law.id).toBe('linear');
  expect(fit(sizes, sizes.map((n) => (n * (n - 1)) / 2))!.law.id).toBe('quadratic');
  expect(fit(sizes, sizes.map((n) => 3 * n * Math.log2(n)))!.law.id).toBe('linearithmic');
  expect(fit(sizes, sizes.map((n) => 1 + Math.log2(n)))!.law.id).toBe('log');
  expect(fit(sizes, sizes.map(() => 4))!.law.id).toBe('constant');
});

test('measured counts from the lab are recognised', () => {
  // All array operations, random order.
  expect(fit(sizes, [111.67, 302.67, 761.67, 1843.0, 4320.0, 9911.0])!.law.id).toBe('linearithmic'); // merge sort
  expect(fit(sizes, [31.67, 122.0, 476.33, 1881.0, 7988.67, 33987.0])!.law.id).toBe('quadratic'); // insertion sort
  expect(fit(sizes, [131.33, 266.0, 540.67, 1086.0, 2170.0, 4346.0])!.law.id).toBe('linear'); // counting sort
});

test('the scale is the constant in front', () => {
  const found = fit(sizes, sizes.map((n) => 0.25 * n * n))!;
  expect(found.scale).toBeCloseTo(0.25, 6);
  expect(found.at(100)).toBeCloseTo(2500, 3);
  expect(describeFit(found)).toBe('≈ 0.25 · n²');
});

test('too few counts above zero give no fit', () => {
  expect(fit(sizes, [0, 0, 0, 0, 0, 0])).toBeNull();
  expect(fit(sizes, [0, 0, 0, 0, 3, 5])).toBeNull();
  expect(describeFit(null)).toBe('too little to tell');
});

test('constants and ticks are rounded for reading', () => {
  expect(constant(0.2581)).toBe('0.26');
  expect(constant(4.84)).toBe('4.8');
  expect(constant(131.4)).toBe('131');
  expect(ticks(49435)).toEqual([0, 10000, 20000, 30000, 40000]);
  expect(ticks(10)).toEqual([0, 2, 4, 6, 8, 10]);
  expect(ticks(0)).toEqual([0]);
});
