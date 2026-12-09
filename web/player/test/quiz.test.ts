// Prediction questions are checked against every golden trace: whatever is asked must have one right
// answer, which is the caption the player goes on to show.

import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { expect, test } from 'vitest';

import { Model } from '../src/model';
import { describe } from '../src/narrate';
import { question } from '../src/quiz';
import type { TraceEvent } from '../src/trace';

const CATALOG = join(__dirname, '..', '..', '..', 'catalog');

function goldens(dir: string): string[] {
  return readdirSync(dir).flatMap((name) => {
    const path = join(dir, name);
    if (statSync(path).isDirectory()) return goldens(path);
    return path.endsWith('.jsonl') ? [path] : [];
  });
}

function load(path: string): TraceEvent[] {
  return readFileSync(path, 'utf-8').split('\n').filter(Boolean).slice(1).map((line) => JSON.parse(line));
}

test('questions have one right answer, and it is what happens next', () => {
  let asked = 0;
  let topicsAsked = 0;
  const all = goldens(CATALOG);
  for (const path of all) {
    const events = load(path);
    const model = new Model(events);
    let here = 0;
    // A spread of steps through the recording, as the player would meet them.
    const stride = Math.max(7, Math.floor(events.length / 12));
    for (let step = 3; step < events.length; step += stride) {
      const q = question(model, step);
      if (!q) continue;
      here++;
      expect(q.step).toBe(step);
      expect(q.choices.length, path).toBeGreaterThanOrEqual(2);
      expect(q.choices.length, path).toBeLessThanOrEqual(3);
      expect(new Set(q.choices).size, path).toBe(q.choices.length);
      const right = describe(events[step], model.stateAt(step), model.stateAt(step + 1));
      expect(q.choices[q.answer], `${path} step ${step}`).toBe(right);
      for (const choice of q.choices) expect(choice).not.toMatch(/undefined|NaN|\[object/);
    }
    asked += here;
    if (here) topicsAsked++;
  }
  expect(asked).toBeGreaterThan(all.length);
  // Nearly every recording should have something worth asking about.
  expect(topicsAsked / all.length).toBeGreaterThan(0.9);
});

test('setup and annotation steps are never asked about', () => {
  const events: TraceEvent[] = [
    { op: 'array.new', id: 'a', values: [3, 1, 2] } as TraceEvent,
    { op: 'note', text: 'Start' } as TraceEvent,
    { op: 'array.compare', id: 'a', i: 0, j: 1 } as TraceEvent,
    { op: 'array.swap', id: 'a', i: 0, j: 1 } as TraceEvent,
    { op: 'array.compare', id: 'a', i: 1, j: 2 } as TraceEvent,
  ];
  const model = new Model(events);
  expect(question(model, 0)).toBeNull();
  expect(question(model, 1)).toBeNull();
  expect(question(model, 5)).toBeNull();
  const q = question(model, 2)!;
  expect(q.choices).toHaveLength(3);
  expect(q.choices[q.answer]).toBe(describe(events[2], model.stateAt(2), model.stateAt(3)));
});
