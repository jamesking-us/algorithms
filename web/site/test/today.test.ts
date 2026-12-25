import { describe, expect, it } from 'vitest';

import { topics } from '../src/lib/catalog';
import { modules } from '../src/lib/catalog';
import { dayNumber, days, hash, rotation, turn } from '../src/lib/today';

describe('the algorithm of the day', () => {
  const all = topics();
  const order = rotation(all);

  it('gives every topic one day before any comes round again', () => {
    expect(order).toHaveLength(all.length);
    expect(new Set(order.map((topic) => topic.id)).size).toBe(all.length);
    const start = dayNumber(new Date(2027, 0, 1));
    const year = Array.from({ length: all.length }, (_, k) => order[turn(order.length, start + k)].id);
    expect(new Set(year).size).toBe(all.length);
    expect(order[turn(order.length, start + all.length)].id).toBe(year[0]);
  });

  it('does not depend on the order the catalog is read in, and keeps the others in order when one is added', () => {
    expect(rotation([...all].reverse()).map((topic) => topic.id)).toEqual(order.map((topic) => topic.id));
    const more = rotation([...all, { id: 'sorting/a-sort-not-yet-written' }]).map((topic) => topic.id);
    expect(more.filter((id) => id !== 'sorting/a-sort-not-yet-written')).toEqual(order.map((topic) => topic.id));
  });

  it('looks shuffled: neighbours seldom share a module', () => {
    const together = order.filter((topic, k) => k > 0 && topic.module === order[k - 1].module).length;
    expect(together).toBeLessThan(all.length / 5);
  });

  it('changes at midnight where the reader is, and on no other hour', () => {
    const day = dayNumber(new Date(2027, 2, 14, 0, 0, 0));
    expect(dayNumber(new Date(2027, 2, 14, 23, 59, 59))).toBe(day);
    expect(dayNumber(new Date(2027, 2, 13, 23, 59, 59))).toBe(day - 1);
    expect(dayNumber(new Date(2027, 2, 15, 0, 0, 1))).toBe(day + 1);
    // Across the days the clocks change, and across a year's end.
    for (let k = 0, at = new Date(2026, 11, 1); k < 500; k++, at = new Date(at.getFullYear(), at.getMonth(), at.getDate() + 1)) {
      expect(dayNumber(new Date(at.getFullYear(), at.getMonth(), at.getDate() + 1)) - dayNumber(at)).toBe(1);
    }
  });

  it('gives each day its topic, an example to play and the day before', () => {
    const names = new Map(modules().map((module) => [module.letter, module.name]));
    const list = days(all, names);
    expect(list.map((day) => day.id)).toEqual(order.filter((topic) => topic.inputs.length > 0).map((topic) => topic.id));
    for (const [k, day] of list.entries()) {
      expect(day.input, day.id).toBeTruthy();
      expect(day.module, day.id).not.toBe('');
      expect(day.before.id).toBe(list[(k + list.length - 1) % list.length].id);
    }
  });

  it('counts round the list, back as well as forward', () => {
    expect(turn(5, 7)).toBe(2);
    expect(turn(5, 7, 1)).toBe(1);
    expect(turn(5, 0, 1)).toBe(4);
    expect(turn(5, -3)).toBe(2);
    expect(turn(0, 9)).toBe(0);
    expect(hash('sorting/quicksort')).toBe(hash('sorting/quicksort'));
    expect(hash('sorting/quicksort')).not.toBe(hash('sorting/quicksoru'));
  });
});
