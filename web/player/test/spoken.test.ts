// The description in words is checked against every golden trace: it must always say something,
// and never leak a value that was not turned into words.

import { readdirSync, readFileSync, statSync } from 'node:fs';
import { join } from 'node:path';
import { expect, test } from 'vitest';

import { Model } from '../src/model';
import { spoken } from '../src/spoken';
import type { TraceEvent } from '../src/trace';

const CATALOG = join(__dirname, '..', '..', '..', 'catalog');

function goldens(dir: string): string[] {
  return readdirSync(dir).flatMap((name) => {
    const path = join(dir, name);
    if (statSync(path).isDirectory()) return goldens(path);
    return path.endsWith('.jsonl') ? [path] : [];
  });
}

test('every recording can be described at its start, middle and end', () => {
  for (const path of goldens(CATALOG)) {
    const events: TraceEvent[] = readFileSync(path, 'utf-8').split('\n').filter(Boolean).slice(1).map((line) => JSON.parse(line));
    const model = new Model(events);
    for (const step of [0, Math.floor(events.length / 2), events.length]) {
      const text = spoken(model.stateAt(step));
      expect(text, `${path} step ${step}`).toBeTruthy();
      expect(text, `${path} step ${step}`).not.toMatch(/undefined|NaN|\[object|\bnull\b/);
    }
    expect(spoken(model.stateAt(0))).toBe('Nothing has been created yet.');
  }
});

test('an array, a queue over a graph and the call stack are put into words', () => {
  const events = [
    { op: 'array.new', id: 'a', values: [3, 1, 2] },
    { op: 'array.mark', id: 'a', i: 1, state: 'pivot' },
    { op: 'graph.new', id: 'g', directed: false, weighted: false, nodes: [{ label: 'A' }, { label: 'B' }], edges: [[0, 1]] },
    { op: 'seq.new', id: 'frontier', kind: 'queue', of: 'g' },
    { op: 'seq.push_back', id: 'frontier', value: 1 },
    { op: 'call', name: 'visit', args: { u: 1 } },
  ] as unknown as TraceEvent[];
  const text = spoken(new Model(events).stateAt(events.length));
  expect(text).toContain('Array a: 3, 1 (pivot), 2.');
  expect(text).toContain('Queue frontier, front to back: B.');
  expect(text).toContain('Call stack 1 deep, in visit with u 1.');
});
