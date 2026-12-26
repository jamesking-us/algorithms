import { describe, expect, it } from 'vitest';

import { badges, type Outline } from '../src/lib/badges';
import { passedIn, run, schedule, settle, standing, weekNumber } from '../src/lib/challenge';
import { challenges } from '../src/lib/challenges';
import { WEEK, clean, merge, type Progress, type Session } from '../src/lib/progress';
import { CHALLENGE, POINTS, gains, weekStart } from '../src/lib/score';

const DAY = 86_400_000;
/** Monday 4 January 2027, midnight, universal time. */
const MONDAY = Date.UTC(2027, 0, 4);
const pass = (at: number): Session => ({ at, right: 5, asked: 5 });
const fail = (at: number): Session => ({ at, right: 2, asked: 5 });
const five = ['sorting/a', 'sorting/b', 'sorting/c', 'sorting/d', 'sorting/e'];
const passedAll = (from: number): Progress => ({ watched: {}, quizzes: Object.fromEntries(five.map((id, k) => [id, [pass(from + (k + 1) * 1000)]])) });

describe('the weekly challenge', () => {
  const module = (id: string, n: number) => ({ id, name: id.toUpperCase(), topics: Array.from({ length: n }, (_, k) => ({ id: `${id}/t${k}`, title: `T${k}`, summary: '' })) });

  it('gives each week five topics of one module, and the modules take turns', () => {
    const weeks = schedule([module('a', 12), module('b', 5), module('c', 4), module('d', 7)]);
    // Three rounds (the largest module needs three), of the three modules with five topics or more.
    expect(weeks).toHaveLength(9);
    for (const [k, week] of weeks.entries()) {
      expect(week.topics).toHaveLength(CHALLENGE);
      expect(new Set(week.topics.map((topic) => topic.id)).size).toBe(CHALLENGE);
      expect(week.topics.every((topic) => topic.id.startsWith(`${week.module.id}/`))).toBe(true);
      expect(week.module.id).not.toBe(weeks[(k + 1) % weeks.length].module.id);
      expect(week.module.id).not.toBe('c');
    }
    // Every topic of a module with a week has its week.
    const asked = new Set(weeks.flatMap((week) => week.topics.map((topic) => topic.id)));
    expect(asked.size).toBe(12 + 5 + 7);
    // The same list whatever order the catalog is read in.
    expect(schedule([module('d', 7), module('c', 4), module('b', 5), module('a', 12)])).toEqual(weeks);
    expect(schedule([])).toEqual([]);
  });

  it('has weeks for the real catalog: no two running on one module, no topic left out', () => {
    const weeks = challenges();
    expect(weeks.length).toBeGreaterThan(100);
    for (const [k, week] of weeks.entries()) {
      expect(new Set(week.topics.map((topic) => topic.id)).size).toBe(CHALLENGE);
      expect(week.module.id).not.toBe(weeks[(k + 1) % weeks.length].module.id);
      expect(week.module.name).not.toBe('');
    }
    expect(new Set(weeks.flatMap((week) => week.topics.map((topic) => topic.id))).size).toBeGreaterThan(600);
  });

  it('counts a week from Monday at midnight, universal time', () => {
    expect(weekNumber(MONDAY)).toBe(weekNumber(MONDAY - 1) + 1);
    expect(weekNumber(MONDAY + WEEK - 1)).toBe(weekNumber(MONDAY));
    expect(weekNumber(MONDAY + WEEK)).toBe(weekNumber(MONDAY) + 1);
    expect(weekNumber(4 * DAY)).toBe(0);
    expect(weekStart(MONDAY + 3 * DAY)).toBe(MONDAY);
  });

  it('says which of the five are passed this week, and is finished when all are', () => {
    const now = MONDAY + 2 * DAY;
    const some: Progress = { watched: {}, quizzes: { 'sorting/a': [pass(MONDAY - 1000)], 'sorting/b': [fail(MONDAY + 10), pass(MONDAY + 20)], 'sorting/c': [fail(MONDAY + 30)] } };
    expect(passedIn(some, 'sorting/a', MONDAY)).toBeNull();
    expect(standing(some, five, now)).toEqual({ from: MONDAY, until: MONDAY + WEEK, passed: [null, MONDAY + 20, null, null, null], done: null });
    expect(settle(some, five, now)).toBe(some);

    const all = passedAll(MONDAY);
    const done = settle(all, five, now);
    expect(done.challenges).toEqual({ [String(MONDAY)]: now });
    expect(standing(done, five, now).done).toBe(now);
    // Once written down it is not written again, and last week's passes do not finish this week.
    expect(settle(done, five, now + 1000)).toBe(done);
    expect(settle(all, five, MONDAY + WEEK + 10)).toBe(all);
    expect(settle(all, five.slice(0, 4), now)).toBe(all);
  });

  it('earns its points once, and only when the record bears it out', () => {
    const now = MONDAY + 2 * DAY;
    const done = settle(passedAll(MONDAY), five, now);
    const worth = (progress: Progress, known?: (id: string) => boolean) => gains(progress, known).filter((gain) => gain.kind === 'challenge');
    expect(worth(done)).toEqual([{ at: now, points: POINTS.challenge, kind: 'challenge', id: String(MONDAY) }]);
    // Claimed with four passed, with a topic that does not exist, for a week that is no week, or outside the week.
    const four = { ...done, quizzes: Object.fromEntries(Object.entries(done.quizzes).slice(1)) };
    expect(worth(four)).toEqual([]);
    expect(worth(done, (id) => id !== 'sorting/e')).toEqual([]);
    expect(worth({ ...done, challenges: { [String(MONDAY + DAY)]: now } })).toEqual([]);
    expect(worth({ ...done, challenges: { [String(MONDAY)]: MONDAY + WEEK + 5 } })).toEqual([]);
    // Passed after the moment it claims to have been finished.
    expect(worth({ ...done, challenges: { [String(MONDAY)]: MONDAY + 2500 } })).toEqual([]);
    // A clock set forward earns nothing.
    expect(gains(done, () => true, now - 1).some((gain) => gain.kind === 'challenge')).toBe(false);
  });

  it('is kept through cleaning and merging, at the earlier moment of two', () => {
    const now = MONDAY + 2 * DAY;
    const done = settle(passedAll(MONDAY), five, now);
    expect(clean(JSON.parse(JSON.stringify(done)))).toEqual(done);
    expect(clean({ watched: {}, quizzes: {}, challenges: { [String(MONDAY)]: MONDAY + WEEK, nonsense: 5, '12': 'x', [String(MONDAY + WEEK)]: MONDAY + WEEK + 1 } })).toEqual({ watched: {}, quizzes: {}, challenges: { [String(MONDAY + WEEK)]: MONDAY + WEEK + 1 } });
    expect(clean({ watched: {}, quizzes: {}, challenges: [] })).toEqual({ watched: {}, quizzes: {} });
    const other = { ...done, challenges: { [String(MONDAY)]: now - 500, [String(MONDAY - WEEK)]: MONDAY - 10 } };
    expect(merge(done, other).challenges).toEqual({ [String(MONDAY - WEEK)]: MONDAY - 10, [String(MONDAY)]: now - 500 });
    expect(merge(other, done)).toEqual(merge(done, other));
    expect(merge(done, { watched: {}, quizzes: {} }).challenges).toEqual(done.challenges);
    expect('challenges' in merge({ watched: {}, quizzes: {} }, { watched: {}, quizzes: {} })).toBe(false);
  });

  it('counts weeks finished one after another, and gives a badge for the first', () => {
    const weeks = (...starts: number[]): Progress => ({ watched: {}, quizzes: {}, challenges: Object.fromEntries(starts.map((start) => [String(start), start + DAY])) });
    expect(run(weeks(MONDAY - 2 * WEEK, MONDAY - WEEK, MONDAY), MONDAY + DAY)).toBe(3);
    // This week is still open: the run stands on last week.
    expect(run(weeks(MONDAY - 2 * WEEK, MONDAY - WEEK), MONDAY + DAY)).toBe(2);
    expect(run(weeks(MONDAY - 3 * WEEK, MONDAY - WEEK), MONDAY + DAY)).toBe(1);
    expect(run(weeks(MONDAY - 2 * WEEK), MONDAY + DAY)).toBe(0);

    const outline: Outline = { modules: [{ id: 'sorting', name: 'Sorting', topics: five.map((id): [string, string] => [id, id]) }], courses: [] };
    const now = MONDAY + 2 * DAY;
    const badge = (progress: Progress) => badges(progress, outline, now).find((one) => one.id === 'challenge-1')!;
    expect(badge(passedAll(MONDAY)).at).toBeNull();
    expect(badge(settle(passedAll(MONDAY), five, now))).toMatchObject({ at: now, have: 1, need: 1, name: 'A weekly challenge' });
    expect(badges(settle(passedAll(MONDAY), five, now), outline, now).find((one) => one.id === 'challenge-4')).toMatchObject({ at: null, have: 1, need: 4 });
  });
});
