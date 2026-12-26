import { describe, expect, it } from 'vitest';

import { badges, knows, news, type Outline } from '../src/lib/badges';
import { courses, modules, outline, topics } from '../src/lib/catalog';
import { empty, type Progress, type Session } from '../src/lib/progress';

const noon = (day: number) => new Date(2027, 0, day, 12).getTime();
const ids = (module: string, many: number) => Array.from({ length: many }, (_, k) => `${module}/topic-${k}`);
const small: Outline = {
  modules: [
    { id: 'a', name: 'Module A', topics: ids('a', 3).map((id) => [id, id]) },
    { id: 'b', name: 'Module B', topics: ids('b', 9).map((id) => [id, id]) },
  ],
  courses: [{ id: 'short', name: 'Short', topics: ['a/topic-0', 'b/topic-0'] }],
};
const good = (day: number): Session => ({ at: noon(day), right: 4, asked: 5 });
const poor = (day: number): Session => ({ at: noon(day), right: 3, asked: 5 });
const passing = (topics: string[], day = 1): Progress => ({ watched: {}, quizzes: Object.fromEntries(topics.map((id, k) => [id, [{ ...good(day), at: noon(day) + k }]])) });
const badge = (progress: Progress, id: string, now = noon(300), of = small) => badges(progress, of, now).find((one) => one.id === id)!;

describe('badges', () => {
  it('are all unearned for an empty record, each with a name, a line and somewhere to go', () => {
    const all = badges(empty(), outline(), noon(1));
    expect(all.length).toBe(1 + 1 + 4 + 1 + 3 + 1 + 3 + courses().length + modules().length);
    expect(new Set(all.map((one) => one.id)).size).toBe(all.length);
    expect(new Set(all.map((one) => one.name)).size).toBe(all.length);
    for (const one of all) {
      expect(one).toMatchObject({ at: null, have: 0 });
      expect(one.need).toBeGreaterThan(0);
      expect(one.how).toMatch(/^[A-Z].*\.$/);
    }
    expect(all.find((one) => one.id === 'passed-all')!.need).toBe(topics().length);
  });

  it('are given for watching and passing, at the moment it happened', () => {
    const progress: Progress = { watched: { 'a/topic-1': { at: noon(3) }, 'a/topic-0': { at: noon(2) }, 'a/topic-2': { at: noon(1), gone: true } }, quizzes: { 'a/topic-0': [poor(4), good(5)] } };
    expect(badge(progress, 'watched-1')).toMatchObject({ at: noon(2), have: 1, need: 1 });
    expect(badge(progress, 'passed-1')).toMatchObject({ at: noon(5), have: 1 });
    expect(badge(progress, 'passed-10')).toMatchObject({ at: null, have: 1, need: 10 });
    expect(badge({ watched: {}, quizzes: { 'a/topic-0': [poor(1)] } }, 'passed-1')).toMatchObject({ at: null, have: 0 });
  });

  it('count to ten, a module, a course and the whole catalog', () => {
    const nine = passing([...ids('b', 9)]);
    expect(badge(nine, 'passed-10')).toMatchObject({ at: null, have: 9 });
    expect(badge(nine, 'module-b')).toMatchObject({ at: noon(1) + 8, have: 9, need: 9 });
    expect(badge(nine, 'module-a')).toMatchObject({ at: null, have: 0, need: 3 });
    expect(badge(nine, 'course-short')).toMatchObject({ at: null, have: 1, need: 2 });
    const all = passing([...ids('b', 9), ...ids('a', 3)]);
    expect(badge(all, 'passed-10').at).toBe(noon(1) + 9);
    expect(badge(all, 'course-short').at).toBe(noon(1) + 9);
    expect(badge(all, 'passed-all')).toMatchObject({ at: noon(1) + 11, have: 12, need: 12 });
  });

  it('reach the larger numbers in the real catalog', () => {
    const real = outline();
    const everything = passing(topics().map((topic) => topic.id));
    expect(badges(everything, real, noon(300)).filter((one) => one.at === null).map((one) => one.id)).toEqual(['watched-1', 'streak-3', 'streak-7', 'streak-30', 'kept-10', 'challenge-1', 'challenge-4', 'challenge-12']);
    const some = passing(topics().slice(0, 100).map((topic) => topic.id));
    for (const [need, got] of [[50, true], [100, true], [250, false]] as const) expect(badge(some, `passed-${need}`, noon(300), real).at !== null).toBe(got);
  });

  it('count the longest run of days, and keep it when the run is over', () => {
    const on = (...days: number[]): Progress => ({ watched: Object.fromEntries(days.map((day, k) => [`a/topic-${k}`, { at: noon(day) }])), quizzes: {} });
    expect(badge(on(1, 2), 'streak-3')).toMatchObject({ at: null, have: 2, need: 3 });
    expect(badge(on(1, 2, 4), 'streak-3')).toMatchObject({ at: null, have: 2 });
    expect(badge(on(1, 2, 3, 9), 'streak-3')).toMatchObject({ at: noon(3), have: 3 });
    expect(badge(on(1, 2, 3), 'streak-7')).toMatchObject({ at: null, have: 3 });
    expect(badge(on(...Array.from({ length: 30 }, (_, k) => k + 1)), 'streak-30').at).toBe(noon(30));
  });

  it('count a topic kept once it has reached the last box, even if it falls back later', () => {
    // Up a box on each of four later days: the first sitting puts it in the first box.
    const climb = [good(1), good(2), good(5), good(12), good(28)];
    const kept = (many: number, sessions: Session[]): Progress => ({ watched: {}, quizzes: Object.fromEntries([...ids('b', 9), ...ids('a', 3)].slice(0, many).map((id) => [id, sessions])) });
    expect(badge(kept(9, climb), 'kept-10')).toMatchObject({ at: null, have: 9 });
    expect(badge(kept(10, climb), 'kept-10')).toMatchObject({ at: noon(28), have: 10 });
    expect(badge(kept(10, climb.slice(0, 4)), 'kept-10')).toMatchObject({ at: null, have: 0 });
    expect(badge(kept(10, [...climb, { at: noon(70), right: 0, asked: 5 }]), 'kept-10').at).toBe(noon(28));
  });

  it('take no account of topics that do not exist, or of a clock set forward', () => {
    expect(knows(small)('a/topic-0')).toBe(true);
    expect(knows(small)('a/gone')).toBe(false);
    expect(badge(passing(['a/gone']), 'passed-1')).toMatchObject({ at: null, have: 0 });
    expect(badge(passing(['a/topic-0'], 9), 'passed-1', noon(8))).toMatchObject({ at: null, have: 0 });
  });
});

describe('what a change has earned', () => {
  it('names new badges and the level, and nothing twice', () => {
    const now = noon(1) + 1000;
    const watched: Progress = { watched: { 'b/topic-1': { at: noon(1) } }, quizzes: {} };
    expect(news(empty(), watched, small, now)).toEqual([{ id: 'watched-1', text: 'Badge earned: First topic watched' }]);
    const both: Progress = { ...watched, quizzes: { 'b/topic-1': [good(1)] } };
    expect(news(watched, both, small, now).map((one) => one.id)).toEqual(['passed-1']);
    const more: Progress = { ...both, watched: { ...both.watched, 'b/topic-2': { at: noon(1) } } };
    expect(news(both, more, small, now)).toEqual([{ id: 'level-2', text: 'Level 2 reached' }]);
    expect(news(more, more, small, now)).toEqual([]);
    expect(news(more, both, small, now)).toEqual([]);
  });
});
