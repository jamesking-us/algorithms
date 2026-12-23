import { describe, expect, it } from 'vitest';

import { cellFit, columnWidth, decimalsFor, mostSize, sampleValues, tableDecimals, tileNumber, WIDEST_COLUMN, widestTexts } from '../src/table';

describe('tileNumber', () => {
  it('shows reals briefly, without a leading zero, and never in exponent notation', () => {
    expect([0.03875, 0.7784, 4.5, 12.345, 153.6, -0.25, 7].map((v) => tileNumber(v))).toEqual(['.039', '.78', '4.5', '12', '154', '-.25', '7']);
    expect([0.000081, -4.1e-10, 3.4e-7, 1.733e-17].map((v) => tileNumber(v))).toEqual(['0', '0', '0', '0']);
    expect(tileNumber(0.0099)).toBe('.010');
  });

  it('writes every real with the decimals it is given, and zero at that precision as 0', () => {
    expect([0.375, 0.05, 0.001, -0.004, 1, 0.3].map((v) => tileNumber(v, 2))).toEqual(['.38', '.05', '0', '0', '1', '.30']);
    expect(tileNumber(2.5, 0)).toBe('3');
    expect(tileNumber(62.8125, 1)).toBe('62.8');
  });

  it('never writes an integer in exponent notation, however large', () => {
    expect(tileNumber(1e21)).toBe('1000000000000000000000');
    expect(tileNumber(-2.5e22)).toBe('-25000000000000000000000');
  });

  it('keeps integers exact', () => {
    expect(tileNumber(123456, 2)).toBe('123456');
    expect(tileNumber(-3, 1)).toBe('-3');
  });
});

describe('decimalsFor', () => {
  it('gives about two significant figures to the largest value', () => {
    expect([250, 25, 2.5, 0.25, 0.025, 0.0025, 0.00025].map(decimalsFor)).toEqual([0, 0, 1, 2, 3, 3, 3]);
    expect(decimalsFor(0)).toBe(0);
  });
});

describe('tableDecimals', () => {
  it('uses one number of decimals for a table of reals of a size', () => {
    expect(tableDecimals([0.5, 0.25, 0.125, 0.75], 2, 2)).toEqual([2, 2, 2, 2]);
    expect(tableDecimals([3.58, -0.21, 1, 2.23], 2, 2)).toEqual([1, 1, 1, 1]);
  });

  it('chooses one number of decimals for each column when the columns differ', () => {
    // Two columns: probabilities and errors of a different size.
    const values = [0.5, 12.25, 0.125, 3.5, 0.0625, 40.75];
    expect(tableDecimals(values, 3, 2)).toEqual([2, 0, 2, 0, 2, 0]);
  });

  it('goes by rows where a column mixes sizes but its row does not', () => {
    const values = [0.5, 0.25, 0.125, 0.75, 120.5, 98.25, 101.5, 130.75];
    expect(tableDecimals(values, 2, 4)).toEqual([2, 2, 2, 2, 0, 0, 0, 0]);
  });

  it('leaves a value its own decimals when neither its column nor its row has one size', () => {
    const values = [0.001, 250.5, 300.5, 0.002];
    expect(tableDecimals(values, 2, 2)).toEqual([null, null, null, null]);
  });

  it('leaves tiles of integers and text alone', () => {
    expect(tableDecimals([1, 'gen', null, 2], 2, 2)).toEqual([null, null, null, null]);
  });
});

describe('sampleValues', () => {
  it('takes the largest real written to each tile in the whole trace', () => {
    const final = { id: 't', cols: 2, values: [1, null, 0.5, 2] };
    const events = [
      { op: 'grid.set', id: 't', r: 0, c: 0, value: 0.75 },
      { op: 'grid.set', id: 'other', r: 0, c: 1, value: 99.5 },
      { op: 'grid.set', id: 't', r: 1, c: 0, value: 0.25 },
      { op: 'grid.set', id: 't', r: 1, c: 1, value: 30.5 },
    ];
    expect(sampleValues(final, events)).toEqual([0.75, null, 0.5, 30.5]);
  });
});

describe('column widths', () => {
  it('keeps a tile for up to three characters and widens a column for longer text, within limits', () => {
    expect([0, 1, 3].map(columnWidth)).toEqual([1, 1, 1]);
    expect(columnWidth(7)).toBeGreaterThan(1.9);
    expect(columnWidth(7)).toBeLessThan(2.2);
    expect(columnWidth(50)).toBe(WIDEST_COLUMN);
  });

  it('sets text at full size where its column was made for it, and smaller only past the widest column', () => {
    for (const chars of [1, 3, 5, 8, 10]) expect(cellFit(chars, columnWidth(chars))).toBe(1);
    expect(cellFit(4)).toBeCloseTo(0.77, 2);
    expect(cellFit(20, columnWidth(20))).toBeLessThan(0.6);
  });

  it('finds the longest text each column holds at any time, numbers as the tiles write them', () => {
    const final = { id: 't', cols: 3, values: ['holding', 0.5, null] as (number | string | null)[] };
    const events = [
      { op: 'grid.new', id: 't', values: [[null, null, null]] },
      { op: 'grid.text', id: 't', r: 0, c: 0, text: 'waiting' },
      { op: 'grid.set', id: 't', r: 0, c: 1, value: 0.123456 },
      { op: 'grid.set', id: 't', r: 0, c: 2, value: 1234567 },
      { op: 'grid.set', id: 'other', r: 0, c: 2, value: 'a much longer text' },
    ];
    expect(widestTexts(final, events, [null, 2, null])).toEqual([7, 3, 7]);
  });
});

describe('mostSize', () => {
  it('keeps text inside its cell and one character no taller than the cell allows', () => {
    expect(mostSize(1)).toBeLessThan(0.7);
    for (const chars of [2, 4, 9]) for (const width of [1, 1.6]) expect(mostSize(chars, width) * 0.61 * chars).toBeLessThan(width);
    expect(mostSize(4, 1.6)).toBeGreaterThan(mostSize(4));
  });
});
