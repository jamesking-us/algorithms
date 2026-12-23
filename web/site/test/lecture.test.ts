import { describe, expect, it } from 'vitest';

import { cleanLecture, decodeLecture, encodeLecture, moved, stopAddress, type Lecture } from '../src/lib/lecture';

const lecture: Lecture = {
  title: 'Week 3: shortest paths — Dijkstra & A*',
  stops: [
    { topic: 'graphs/dijkstra', input: 'small', step: 12, lang: 'java', note: 'Ask: why is the heap needed? ¿Y si los pesos son negativos?' },
    { topic: 'graphs/a-star' },
    { topic: 'sorting/quicksort', step: 40 },
  ],
};

describe('a lecture in a link', () => {
  it('comes back as it went in', () => {
    const text = encodeLecture(lecture);
    expect(text).toMatch(/^[A-Za-z0-9_-]+$/);
    expect(decodeLecture(text)).toEqual(lecture);
  });

  it('is short for a stop that says only its topic', () => {
    expect(encodeLecture({ title: '', stops: [{ topic: 'graphs/a-star' }] }).length).toBeLessThan(40);
  });

  it('is nothing when the text is not a lecture', () => {
    for (const text of ['', 'hello', '%%%', btoa('{"stops":[]}'), btoa('[2,"t",[]]')]) expect(decodeLecture(text)).toBeNull();
  });

  it('drops what a hand-written link should not hold', () => {
    const clean = cleanLecture({
      title: 42,
      stops: [
        { topic: '../../etc/passwd' },
        { topic: 'javascript:alert(1)' },
        { topic: 'graphs/dijkstra', input: 'a b', step: -3, lang: 'cobol', note: '   ' },
        { topic: 'graphs/dijkstra', input: 'small"><script>', step: 2.5 },
        null,
        'graphs/dijkstra',
      ],
    });
    expect(clean).toEqual({ title: '', stops: [{ topic: 'graphs/dijkstra' }, { topic: 'graphs/dijkstra' }] });
  });

  it('keeps no more than two hundred stops', () => {
    const many = { title: 't', stops: Array.from({ length: 500 }, () => ({ topic: 'a/b' })) };
    expect(cleanLecture(many)!.stops).toHaveLength(200);
  });
});

describe('a stop', () => {
  it('has the address of its player', () => {
    expect(stopAddress('/', lecture.stops[0])).toBe('/embed/graphs/dijkstra/#input=small&step=12&lang=java');
    expect(stopAddress('/algorithms/', lecture.stops[1])).toBe('/algorithms/embed/graphs/a-star/#step=0');
  });

  it('moves within its list', () => {
    expect(moved([1, 2, 3, 4], 0, 2)).toEqual([2, 3, 1, 4]);
    expect(moved([1, 2, 3, 4], 3, 0)).toEqual([4, 1, 2, 3]);
    expect(moved([1, 2, 3], 1, 7)).toEqual([1, 2, 3]);
  });
});
