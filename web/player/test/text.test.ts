import { describe, expect, it } from 'vitest';

import { apply, emptyState, type TextState } from '../src/model';
import { describe as caption } from '../src/narrate';
import type { TraceEvent } from '../src/trace';

function run(events: Record<string, unknown>[]) {
  const state = emptyState();
  const captions: string[] = [];
  for (const event of events) {
    const before = structuredClone(state);
    apply(state, event as unknown as TraceEvent);
    captions.push(caption(event as unknown as TraceEvent, before, state));
  }
  return { state, captions };
}

describe('text', () => {
  const start = [
    { op: 'text.new', id: 'text', text: 'AB C' },
    { op: 'text.new', id: 'pattern', text: 'B ' },
  ];

  it('slides one text under another and counts the shifts', () => {
    const { state } = run([...start, { op: 'text.align', id: 'pattern', under: 'text', offset: 0 }, { op: 'text.align', id: 'pattern', under: 'text', offset: 1 }]);
    const pattern = state.structures.pattern as TextState;
    expect([pattern.under, pattern.offset]).toEqual(['text', 1]);
    expect((state.structures.text as TextState).under).toBeNull();
    expect(state.counters.shifts).toBe(2);
  });

  it('says whether compared characters are equal, and names a space', () => {
    const { state, captions } = run([
      ...start,
      { op: 'text.compare', id: 'text', i: 1, other: 'pattern', j: 0 },
      { op: 'text.compare', id: 'text', i: 0, other: 'text', j: 1 },
      { op: 'text.get', id: 'text', i: 2 },
    ]);
    expect(captions.slice(2)).toEqual([
      "Compare text[1] = 'B' with pattern[0] = 'B': equal",
      "Compare text[0] = 'A' with text[1] = 'B': different",
      'Read text[2] = a space',
    ]);
    expect(state.counters).toMatchObject({ comparisons: 2, reads: 1 });
  });

  it('grows, and remembers how much room ranges and pointers have needed', () => {
    const { state } = run([
      ...start,
      { op: 'text.append', id: 'text', text: 'DE' },
      { op: 'text.mark', id: 'text', i: 5, state: 'done' },
      { op: 'text.range', id: 'text', name: 'window', lo: 0, hi: 2 },
      { op: 'text.range', id: 'text', name: 'match', lo: 1, hi: 1 },
      { op: 'text.range', id: 'text', name: 'window', lo: 1, hi: 0 },
      { op: 'text.pointer', id: 'text', name: 'i', i: 3 },
      { op: 'text.pointer', id: 'text', name: 'j', i: 3 },
      { op: 'text.pointer', id: 'text', name: 'j', i: -1 },
    ]);
    const text = state.structures.text as TextState;
    expect(text.chars.join('')).toBe('AB CDE');
    expect(text.marks).toEqual([null, null, null, null, null, 'done']);
    expect(Object.keys(text.ranges)).toEqual(['match']);
    expect(text.pointers).toEqual({ i: 3 });
    expect(text.extent).toEqual({ ranges: 2, pointers: 2 });
  });
});
