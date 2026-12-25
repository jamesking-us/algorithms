import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

import { webvtt } from '../src/film';
import { Model } from '../src/model';
import { Score } from '../src/sound';
import { sayable, sayingTime, voiceRate } from '../src/speech';
import type { TraceEvent } from '../src/trace';

const SORT: TraceEvent[] = [
  { op: 'array.new', id: 'a', values: [10, 40, 20, 30] },
  { op: 'array.compare', id: 'a', i: 0, j: 1 },
  { op: 'array.swap', id: 'a', i: 1, j: 2 },
  { op: 'array.mark', id: 'a', i: 3, state: 'done' },
  { op: 'array.get', id: 'a', i: 3 },
  { op: 'array.set', id: 'a', i: 0, value: 40 },
  { op: 'note', text: 'Sorted.' },
];

function notes(events: TraceEvent[]) {
  const model = new Model(events);
  const score = new Score(events);
  return events.map((event, k) => score.at(event, structuredClone(model.stateAt(k + 1))));
}

describe('the run as sound', () => {
  const played = notes(SORT);

  it('gives a comparison and a swap two notes, a read and a write one', () => {
    expect(played.map((tones) => tones.length)).toEqual([0, 2, 2, 0, 1, 1, 0]);
  });

  it('is silent on steps that only annotate', () => {
    expect(played[0]).toEqual([]);
    expect(played[3]).toEqual([]);
    expect(played[6]).toEqual([]);
  });

  it('pitches a larger value higher, over three octaves from the smallest to the largest', () => {
    const [ten, forty] = played[1];
    expect(forty.freq).toBeGreaterThan(ten.freq);
    expect(forty.freq / ten.freq).toBeCloseTo(8, 6);
    // After the swap position 1 holds 20 and position 2 holds 40.
    expect(played[2][0].freq).toBeLessThan(played[2][1].freq);
    expect(played[2][1].freq).toBeCloseTo(forty.freq, 6);
  });

  it('places a note left or right by where in the array it is', () => {
    const [first, second] = played[1];
    expect(first.pan).toBeLessThan(second.pan);
    expect(played[4][0].pan).toBeGreaterThan(0);
    for (const tones of played) for (const tone of tones) expect(Math.abs(tone.pan)).toBeLessThanOrEqual(1);
  });

  it('keeps one pitch when every value is the same', () => {
    const flat = notes([{ op: 'array.new', id: 'a', values: [5, 5, 5] }, { op: 'array.compare', id: 'a', i: 0, j: 2 }]);
    expect(flat[1][0].freq).toBe(flat[1][1].freq);
    expect(Number.isFinite(flat[1][0].freq)).toBe(true);
  });

  it('gives other structures a note for the value or the place touched', () => {
    const events: TraceEvent[] = [
      { op: 'grid.new', id: 'dp', rows: 2, cols: 3, walls: [], values: null },
      { op: 'grid.set', id: 'dp', r: 0, c: 0, value: 1 },
      { op: 'grid.set', id: 'dp', r: 1, c: 2, value: 9 },
      { op: 'grid.get', id: 'dp', r: 0, c: 0 },
    ];
    const [, low, high, read] = notes(events);
    expect(low).toHaveLength(1);
    expect(high[0].freq).toBeGreaterThan(low[0].freq);
    expect(read[0].level).toBeLessThan(low[0].level);
  });

  it('makes notes a speaker can play: audible pitches, sensible lengths', () => {
    for (const tones of played) {
      for (const tone of tones) {
        expect(tone.freq).toBeGreaterThanOrEqual(190);
        expect(tone.freq).toBeLessThanOrEqual(1600);
        expect(tone.ms).toBeGreaterThan(50);
        expect(tone.level).toBeGreaterThan(0);
        expect(tone.level).toBeLessThanOrEqual(1);
      }
    }
  });
});

describe('every recording in the catalog', () => {
  const CATALOG = join(__dirname, '..', '..', '..', 'catalog');
  const goldens = (dir: string): string[] => readdirSync(dir).flatMap((name) => {
    const path = join(dir, name);
    if (statSync(path).isDirectory()) return goldens(path);
    return path.endsWith('.jsonl') ? [path] : [];
  });

  it('can be played: every note has a pitch, a place and a length', () => {
    let heard = 0;
    for (const path of goldens(CATALOG)) {
      const events: TraceEvent[] = readFileSync(path, 'utf-8').split('\n').filter(Boolean).slice(1).map((line) => JSON.parse(line));
      const model = new Model(events);
      const score = new Score(events);
      events.forEach((event, k) => {
        for (const tone of score.at(event, model.stateAt(k + 1))) {
          heard++;
          if (!(tone.freq >= 190 && tone.freq <= 1600 && Math.abs(tone.pan) <= 1 && tone.ms > 0 && tone.level > 0 && tone.level <= 1)) {
            throw new Error(`${path} step ${k + 1} (${event.op}): ${JSON.stringify(tone)}`);
          }
        }
      });
    }
    expect(heard).toBeGreaterThan(100000);
  }, 120000);
});

describe('the captions aloud', () => {
  it('says symbols as words', () => {
    expect(sayable('a[3] ≤ a[4]: no swap')).toBe('a at 3 at most a at 4: no swap');
    expect(sayable('Relax A → B: 7 < ∞')).toBe('Relax A to B: 7 < infinity');
    expect(sayable('about n² steps · 3 × 4')).toBe('about n squared steps, 3 times 4');
    expect(sayable('  spaced   out ')).toBe('spaced out');
  });

  it('speaks faster with the run, within what a voice can do', () => {
    expect(voiceRate(1)).toBe(1);
    expect(voiceRate(2)).toBeGreaterThan(voiceRate(1));
    expect(voiceRate(0.25)).toBeGreaterThanOrEqual(0.7);
    expect(voiceRate(8)).toBeLessThanOrEqual(2);
  });

  it('allows longer for a longer caption', () => {
    expect(sayingTime('Swap 3 and 7')).toBeGreaterThan(1000);
    expect(sayingTime('Swap 3 and 7, because the left one is larger than the right one')).toBeGreaterThan(sayingTime('Swap 3 and 7') * 2);
    expect(sayingTime('Swap 3 and 7', 2)).toBeLessThan(sayingTime('Swap 3 and 7'));
  });
});

describe('the captions of a film as a file', () => {
  it('writes WebVTT with a cue for each caption', () => {
    const text = webvtt([
      { from: 0, to: 1.5, text: 'Compare 10 and 40' },
      { from: 1.5, to: 3725.25, text: 'Swap 40 and 20' },
    ]);
    expect(text).toBe('WEBVTT\n\n1\n00:00:00.000 --> 00:00:01.500\nCompare 10 and 40\n\n2\n00:00:01.500 --> 01:02:05.250\nSwap 40 and 20\n');
  });

  it('leaves out captions with no time or no words, and keeps the format safe', () => {
    const text = webvtt([
      { from: 1, to: 1, text: 'never on screen' },
      { from: 1, to: 2, text: '  ' },
      { from: 2, to: 3, text: 'a --> b\nsecond line' },
    ]);
    expect(text).toBe('WEBVTT\n\n1\n00:00:02.000 --> 00:00:03.000\na → b second line\n');
  });
});
