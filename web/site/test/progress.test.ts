import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';

import {
  BOXES, PROGRESS_KEY, Sitting, Watching, change, clean, dayAfter, dueAt, empty, exported, forget, imported, load, mark, merge, record, review,
  reviews, unmark, watchedAt, watchedTopics, whenDue, type Session,
} from '../src/lib/progress';

import { passes } from '../src/lib/score';

const HEAP = 'trees/binary-heap';
const DIJKSTRA = 'graphs/dijkstra';
const day = (n: number, hour = 12) => new Date(2027, 0, n, hour).getTime();

describe('watching a run', () => {
  const run = (watching: Watching, from: number, to: number, length: number, input = 'small') => {
    let done = false;
    for (let step = from; step <= to; step++) done = watching.see({ input, step, length });
    return done;
  };

  it('counts a run played or stepped to its last step', () => {
    const watching = new Watching();
    expect(run(watching, 0, 19, 20)).toBe(false);
    expect(run(watching, 20, 20, 20)).toBe(true);
  });

  it('does not count a jump to the end', () => {
    const watching = new Watching();
    watching.see({ input: 'small', step: 0, length: 20 });
    expect(watching.see({ input: 'small', step: 20, length: 20 })).toBe(false);
    // Nor a jump back and a few steps to the end.
    expect(run(watching, 12, 20, 20)).toBe(false);
  });

  it('allows a jump over less than half of the steps', () => {
    const watching = new Watching();
    run(watching, 0, 9, 20);
    expect(run(watching, 15, 20, 20)).toBe(true);
  });

  it('does not add up the steps of different inputs, or count going back', () => {
    const watching = new Watching();
    run(watching, 0, 9, 20, 'small');
    expect(run(watching, 15, 20, 20, 'large')).toBe(false);
    for (let step = 19; step >= 0; step--) watching.see({ input: 'large', step, length: 20 });
    expect(watching.see({ input: 'large', step: 20, length: 20 })).toBe(false);
  });

  it('does not count a run of the reader’s own, even while it is still under the old name', () => {
    const watching = new Watching();
    run(watching, 0, 15, 20);
    expect(watching.see({ input: 'small', step: 6, length: 6 })).toBe(false);
    expect(run(watching, 0, 6, 6, 'custom')).toBe(false);
    expect(watching.see({ input: 'small', step: 0, length: 0 })).toBe(false);
  });
});

describe('the record of what was watched', () => {
  it('keeps the first date, and takes a mark back', () => {
    const once = mark(empty(), HEAP, day(3));
    expect(watchedAt(mark(once, HEAP, day(9)), HEAP)).toBe(day(3));
    const undone = unmark(once, HEAP, day(4));
    expect(watchedAt(undone, HEAP)).toBeNull();
    expect(watchedTopics(undone)).toEqual([]);
    expect(watchedAt(mark(undone, HEAP, day(5)), HEAP)).toBe(day(5));
  });

  it('lists the latest first', () => {
    expect(watchedTopics(mark(mark(empty(), HEAP, day(3)), DIJKSTRA, day(5))).map(([id]) => id)).toEqual([DIJKSTRA, HEAP]);
  });

  it('drops what is damaged and keeps the rest', () => {
    for (const bad of [null, undefined, 7, 'text', [], { watched: 'x', quizzes: [1] }]) expect(clean(bad)).toEqual(empty());
    expect(clean({
      watched: { [HEAP]: { at: day(3) }, [DIJKSTRA]: { at: 'yesterday' }, 'not a topic': { at: 1 }, 'a/b': null, __proto__: { at: 1 } },
      quizzes: { [HEAP]: [{ at: day(3), right: 4, asked: 5 }, { at: day(4), right: 9, asked: 5 }, null, 'x'], [DIJKSTRA]: 'x', 'a/b': [{}] },
    })).toEqual({ watched: { [HEAP]: { at: day(3) } }, quizzes: { [HEAP]: [{ at: day(3), right: 4, asked: 5 }] } });
  });

  it('merges two records the same way round or the other', () => {
    const start = mark(empty(), HEAP, day(1));
    const one = record(mark(start, DIJKSTRA, day(2)), HEAP, { at: day(2), right: 5, asked: 5 });
    const two = record(record(unmark(start, HEAP, day(3)), HEAP, { at: day(2), right: 6, asked: 7 }), HEAP, { at: day(4), right: 1, asked: 5 });
    const both = merge(one, two);
    expect(merge(two, one)).toEqual(both);
    expect(merge(both, one)).toEqual(both);
    expect(watchedAt(both, HEAP)).toBeNull();
    expect(watchedAt(both, DIJKSTRA)).toBe(day(2));
    // One sitting written twice is one sitting, at its longest.
    expect(both.quizzes[HEAP]).toEqual([{ at: day(2), right: 6, asked: 7 }, { at: day(4), right: 1, asked: 5 }]);
  });

  it('goes to a file and back', () => {
    const progress = record(unmark(mark(mark(empty(), HEAP, day(3)), DIJKSTRA, day(4)), HEAP, day(5)), HEAP, { at: day(3), right: 4, asked: 5 });
    expect(imported(exported(progress))).toEqual(progress);
    for (const bad of ['', 'null', '[]', '{}', '{"kind":"lecture"}', '{"kind":']) expect(imported(bad)).toBeNull();
  });
});

describe('a sitting', () => {
  it('adds up answers across runs, where the player’s own score starts again', () => {
    const sitting = new Sitting();
    sitting.answer({ right: 1, asked: 1 }, day(1));
    sitting.answer({ right: 1, asked: 2 }, day(1) + 10);
    sitting.answer({ right: 1, asked: 1 }, day(1) + 20);
    expect(sitting.answer({ right: 2, asked: 2 }, day(1) + 30)).toEqual({ at: day(1), right: 3, asked: 4 });
  });

  it('ends when the page is left for hours', () => {
    const sitting = new Sitting();
    sitting.answer({ right: 1, asked: 1 }, day(1));
    expect(sitting.answer({ right: 2, asked: 2 }, day(2))).toEqual({ at: day(2), right: 1, asked: 1 });
  });

  it('is not taken back below what it was for: the answer that would do so begins the next', () => {
    const sitting = new Sitting(passes);
    let score = { right: 0, asked: 0 };
    const answer = (right: boolean, at: number) => sitting.answer((score = { right: score.right + Number(right), asked: score.asked + 1 }), at);
    for (const [k, right] of [true, true, false, true].entries()) answer(right, day(1) + k);
    expect(answer(true, day(1) + 4)).toEqual({ at: day(1), right: 4, asked: 5 });
    expect(answer(false, day(1) + 5)).toEqual({ at: day(1) + 5, right: 0, asked: 1 });
    expect(answer(true, day(1) + 6)).toEqual({ at: day(1) + 5, right: 1, asked: 2 });
  });
});

describe('the reviews', () => {
  const sat = (n: number, right: number, asked = 5): Session => ({ at: day(n), right, asked });

  it('begin the day after the first sitting, however it went', () => {
    expect(review([])).toBeNull();
    for (const right of [0, 3, 5]) expect(review([sat(1, right)])).toMatchObject({ box: 1, due: day(2, 0) });
    // Late in the evening is still the same day.
    expect(review([{ at: day(1, 23), right: 5, asked: 5 }])!.due).toBe(day(2, 0));
  });

  it('move out a box at a time with good sittings, and stop at the last', () => {
    const sessions: Session[] = [];
    let at = 1;
    for (const [k, days] of [...BOXES, 35, 35].entries()) {
      sessions.push(sat(at, 4));
      expect(review(sessions)).toMatchObject({ box: Math.min(k + 1, 5), due: day(at + days, 0) });
      at += days;
    }
  });

  it('go back to the first box under 60%, and stay between 60% and 80%', () => {
    expect(review([sat(1, 5), sat(2, 5), sat(5, 3)])).toMatchObject({ box: 2, due: day(8, 0) });
    expect(review([sat(1, 5), sat(2, 5), sat(5, 2)])).toMatchObject({ box: 1, due: day(6, 0) });
    expect(review([sat(1, 5), sat(2, 79, 100)])!.box).toBe(1);
    expect(review([sat(1, 5), sat(2, 80, 100)])!.box).toBe(2);
  });

  it('go up at most once a day', () => {
    const [first, second] = [day(1, 9), day(1, 15)].map((at) => ({ at, right: 5, asked: 5 }));
    expect(review([first, second])).toMatchObject({ box: 1, due: day(2, 0) });
  });

  it('are due from the start of their day', () => {
    const progress = record(record(empty(), HEAP, sat(1, 5)), DIJKSTRA, sat(3, 5));
    expect(reviews(progress).map(({ id }) => id)).toEqual([HEAP, DIJKSTRA]);
    expect(dueAt(progress, day(2, 0) - 1)).toEqual([]);
    expect(dueAt(progress, day(2, 0)).map(({ id }) => id)).toEqual([HEAP]);
    expect(dueAt(progress, day(9)).length).toBe(2);
  });

  it('are put in words', () => {
    expect(whenDue(day(1, 0), day(3))).toBe('today');
    expect(whenDue(day(4, 0), day(3, 23))).toBe('tomorrow');
    expect(whenDue(day(6, 0), day(3))).toBe('in 3 days, on 6 January');
    expect(dayAfter(day(31), 1)).toBe(new Date(2027, 1, 1).getTime());
  });
});

describe('the browser’s storage', () => {
  let held: Map<string, string>;
  beforeEach(() => {
    held = new Map();
    vi.stubGlobal('localStorage', {
      getItem: (key: string) => held.get(key) ?? null,
      setItem: (key: string, value: string) => void held.set(key, value),
      removeItem: (key: string) => void held.delete(key),
    });
  });
  afterEach(() => vi.unstubAllGlobals());

  it('starts empty, and from damaged text', () => {
    expect(load()).toEqual(empty());
    held.set(PROGRESS_KEY, '{"watched":');
    expect(load()).toEqual(empty());
    expect(change((progress) => mark(progress, HEAP, day(1)))).not.toBeNull();
    expect(watchedAt(load(), HEAP)).toBe(day(1));
  });

  it('does not lose what another tab has written since', () => {
    change((progress) => mark(progress, HEAP, day(1)));
    const old = load();
    // The other tab.
    change((progress) => mark(progress, DIJKSTRA, day(2)));
    expect(watchedAt(old, DIJKSTRA)).toBeNull();
    change((progress) => record(progress, HEAP, { at: day(3), right: 5, asked: 5 }));
    expect(watchedTopics(load()).length).toBe(2);
    expect(reviews(load()).length).toBe(1);
  });

  it('says so when the browser will not keep it, and forgets when asked', () => {
    change((progress) => mark(progress, HEAP, day(1)));
    forget();
    expect(load()).toEqual(empty());
    vi.stubGlobal('localStorage', { getItem: () => { throw new Error('no'); }, setItem: () => { throw new Error('full'); }, removeItem: () => { throw new Error('no'); } });
    expect(load()).toEqual(empty());
    expect(change((progress) => mark(progress, HEAP, day(1)))).toBeNull();
    expect(forget).not.toThrow();
  });
});
