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
    expect(text.extent).toEqual({ ranges: 2, pointers: 2, length: 6 });
  });

  it('edits in place, keeping the marks of characters left alone', () => {
    const { state, captions } = run([
      ...start,
      { op: 'text.mark', id: 'text', i: 3, state: 'done' },
      { op: 'text.splice', id: 'text', i: 1, count: 1, text: 'X' },
      { op: 'text.splice', id: 'text', i: 0, count: 0, text: '>>' },
      { op: 'text.splice', id: 'text', i: 3, count: 0, text: 'y' },
      { op: 'text.splice', id: 'text', i: 7, count: 0, text: '!' },
      { op: 'text.splice', id: 'text', i: 2, count: 2, text: '' },
      { op: 'text.splice', id: 'text', i: 0, count: 2, text: 'ok' },
      { op: 'text.splice', id: 'text', i: 0, count: 6, text: '' },
    ]);
    expect(captions.slice(3)).toEqual([
      "Change text[1] from 'B' to 'X'",
      'Put ">>" at the front of text',
      "Insert 'y' at position 3 of text",
      "Add '!' to the end of text",
      'Remove "Ay" from text',
      'Replace ">>" with "ok" in text',
      'Clear text',
    ]);
    const text = state.structures.text as TextState;
    expect(text.chars).toEqual([]);
    expect(text.extent.length).toBe(8);
    expect(state.counters.writes).toBe(7);
  });

  it('moves marks along with the characters around an edit', () => {
    const { state } = run([
      ...start,
      { op: 'text.mark', id: 'text', i: 3, state: 'done' },
      { op: 'text.splice', id: 'text', i: 0, count: 1, text: 'xyz' },
    ]);
    const text = state.structures.text as TextState;
    expect(text.chars.join('')).toBe('xyzB C');
    expect(text.marks).toEqual([null, null, null, null, null, 'done']);
  });
});
