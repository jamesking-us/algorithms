import { describe, expect, it } from 'vitest';

import { clean, merge, type Progress, type Session } from '../src/lib/progress';
import { MOST, POINTS, best, gains, level, passed, passedAt, passes, points, standing, streak, weekStart } from '../src/lib/score';

const DAY = 86_400_000;
const noon = (y: number, m: number, d: number) => new Date(y, m - 1, d, 12).getTime();
const sitting = (at: number, right: number, asked: number): Session => ({ at, right, asked });

describe('what progress is worth', () => {
  it('passes a topic on four in five of at least five questions', () => {
    expect(passes(sitting(1, 4, 5))).toBe(true);
    expect(passes(sitting(1, 5, 5))).toBe(true);
    expect(passes(sitting(1, 3, 5))).toBe(false);
    expect(passes(sitting(1, 4, 4))).toBe(false);
    expect(passes(sitting(1, 8, 10))).toBe(true);
    expect(passes(sitting(1, 7, 10))).toBe(false);
    expect(passedAt([sitting(10, 2, 5), sitting(20, 4, 5), sitting(30, 5, 5)])).toBe(20);
    expect(passedAt([sitting(10, 2, 5)])).toBeNull();
    expect(passedAt(undefined)).toBeNull();
    expect(best([sitting(10, 2, 5), sitting(20, 3, 5), sitting(30, 2, 2)])).toEqual(sitting(20, 3, 5));
    expect(best([])).toBeNull();
  });

  it('earns points once for each thing, with the moment it happened', () => {
    const t = noon(2027, 3, 1);
    const progress: Progress = {
      watched: { 'sorting/quicksort': { at: t }, 'sorting/heapsort': { at: t + 5, gone: true } },
      quizzes: {
        // Passed on the first day, then kept on three later days; a second good sitting the same day earns nothing.
        'sorting/quicksort': [sitting(t + 10, 5, 5), sitting(t + 20, 5, 5), sitting(t + DAY, 5, 5), sitting(t + 4 * DAY, 4, 5), sitting(t + 11 * DAY, 5, 5)],
        // Never passed: nothing, however often it is tried.
        'graphs/dijkstra': [sitting(t, 2, 5), sitting(t + DAY, 3, 5)],
      },
    };
    const all = gains(progress);
    expect(all.map((gain) => [gain.kind, gain.id, gain.at - t])).toEqual([
      ['watched', 'sorting/quicksort', 0], ['passed', 'sorting/quicksort', 10],
      ['kept', 'sorting/quicksort', DAY], ['kept', 'sorting/quicksort', 4 * DAY], ['kept', 'sorting/quicksort', 11 * DAY],
    ]);
    expect(points(all)).toBe(POINTS.watched + POINTS.passed + 3 * POINTS.kept);
    expect(points(all, t + 2 * DAY)).toBe(2 * POINTS.kept);
    expect(passed(progress)).toEqual([['sorting/quicksort', t + 10]]);
    // Only topics that exist count, and nothing from after the moment given.
    expect(gains(progress, (id) => id !== 'sorting/quicksort')).toEqual([]);
    expect(points(gains(progress, undefined, t + DAY))).toBe(POINTS.watched + POINTS.passed + POINTS.kept);
  });

  it('gives a pass on a later day what a pass is worth, and counts coming back from then on', () => {
    const t = noon(2027, 3, 1);
    // Tried and failed on the first day, passed on the second: a pass, and not a coming back as well.
    const tries = [sitting(t, 2, 5), sitting(t + DAY, 5, 5)];
    expect(gains({ watched: {}, quizzes: { 'sorting/quicksort': tries } }).map((gain) => [gain.kind, gain.at - t])).toEqual([['passed', DAY]]);
    expect(gains({ watched: {}, quizzes: { 'sorting/quicksort': [...tries, sitting(t + 2 * DAY, 5, 5)] } }).map((gain) => [gain.kind, gain.at - t])).toEqual([['passed', DAY], ['kept', 2 * DAY]]);
  });

  it('never gives a topic more than its most, however the record is padded', () => {
    const t = noon(2027, 1, 1);
    const sessions = Array.from({ length: 200 }, (_, k) => sitting(t + k * DAY, k % 7 === 3 ? 1 : 5, 5));
    const progress: Progress = { watched: { 'sorting/quicksort': { at: t } }, quizzes: { 'sorting/quicksort': sessions } };
    expect(points(gains(progress))).toBe(MOST);
    expect(MOST).toBe(80);
  });

  it('gives the same points whichever way two records are merged, and after cleaning', () => {
    const t = noon(2027, 3, 1);
    const a: Progress = { watched: { 'sorting/quicksort': { at: t } }, quizzes: { 'sorting/quicksort': [sitting(t + 10, 5, 5)] } };
    const b: Progress = { watched: { 'graphs/dijkstra': { at: t + 3 } }, quizzes: { 'sorting/quicksort': [sitting(t + DAY, 5, 5)] } };
    expect(gains(merge(a, b))).toEqual(gains(merge(b, a)));
    expect(points(gains(merge(a, b)))).toBe(2 * POINTS.watched + POINTS.passed + POINTS.kept);
    expect(gains(clean(JSON.parse(JSON.stringify(merge(a, b)))))).toEqual(gains(merge(a, b)));
  });

  it('starts a week on Monday at midnight, universal time', () => {
    const monday = Date.UTC(2027, 2, 1);
    expect(new Date(monday).getUTCDay()).toBe(1);
    expect(weekStart(monday)).toBe(monday);
    expect(weekStart(monday + 6 * DAY + DAY - 1)).toBe(monday);
    expect(weekStart(monday + 7 * DAY)).toBe(monday + 7 * DAY);
    expect(weekStart(monday - 1)).toBe(monday - 7 * DAY);
  });

  it('counts levels that take longer and longer', () => {
    expect(level(0)).toEqual({ level: 1, from: 0, next: 50 });
    expect(level(49).level).toBe(1);
    expect(level(50)).toEqual({ level: 2, from: 50, next: 150 });
    expect(level(149).level).toBe(2);
    expect(level(150).level).toBe(3);
    expect(level(-5).level).toBe(1);
    for (let total = 0, last = 1; total < 60000; total += 7) {
      const now = level(total);
      expect(now.from <= total && total < now.next).toBe(true);
      expect(now.level >= last).toBe(true);
      last = now.level;
    }
  });

  it('counts days in a row, and lets today still be open', () => {
    const day = (d: number) => noon(2027, 3, d);
    const on = (...days: number[]): Progress => ({ watched: Object.fromEntries(days.map((d, k) => [`sorting/topic-${k}`, { at: day(d) }])), quizzes: {} });
    expect(streak(on(), day(10))).toEqual({ days: 0, best: 0, today: false });
    expect(streak(on(8, 9, 10), day(10))).toEqual({ days: 3, best: 3, today: true });
    expect(streak(on(8, 9), day(10))).toEqual({ days: 2, best: 2, today: false });
    expect(streak(on(7, 8), day(10))).toEqual({ days: 0, best: 2, today: false });
    expect(streak(on(1, 2, 3, 4, 9, 10), day(10))).toEqual({ days: 2, best: 4, today: true });
    // A sitting of questions counts as a day's work too, and a mark taken back does not.
    const mixed: Progress = { watched: { 'sorting/a': { at: day(9) }, 'sorting/b': { at: day(8), gone: true } }, quizzes: { 'sorting/a': [sitting(day(10), 1, 5)] } };
    expect(streak(mixed, day(10))).toEqual({ days: 2, best: 2, today: true });
  });

  it('says where a reader stands', () => {
    const now = Date.UTC(2027, 2, 3, 12);
    const progress: Progress = {
      watched: { 'sorting/quicksort': { at: now - 10 * DAY }, 'graphs/dijkstra': { at: now - 1000 }, 'graphs/prim': { at: now + DAY } },
      quizzes: { 'graphs/dijkstra': [sitting(now - 500, 5, 5)] },
    };
    // The mark dated tomorrow is not counted: a clock set forward earns nothing.
    expect(standing(progress, now)).toEqual({ points: 50, week: 40, watched: 2, passed: 1, level: 2 });
  });
});
