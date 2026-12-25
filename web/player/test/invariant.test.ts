// Every invariant in the catalog is held against every recording of its topic: it must hold at each
// step it applies to, and it must have something to say well before the run is over, or it would be
// true of nothing. A rule that fails here does not go on the site.

import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, it } from 'vitest';

import { inspect, resolve, tone, type Rule } from '../src/invariant';
import { Model } from '../src/model';
import type { TraceEvent } from '../src/trace';

const CATALOG = join(__dirname, '..', '..', '..', 'catalog');
const FILE = join(CATALOG, 'invariants.json');
const rules: Record<string, Rule[]> = existsSync(FILE) ? JSON.parse(readFileSync(FILE, 'utf-8')).topics : {};

function recordings(topic: string): { input: string; events: TraceEvent[] }[] {
  const dir = join(CATALOG, topic, 'golden');
  return readdirSync(dir).filter((name) => name.endsWith('.jsonl')).map((name) => ({
    input: name.replace('.jsonl', ''),
    events: readFileSync(join(dir, name), 'utf-8').split('\n').filter(Boolean).slice(1).map((line) => JSON.parse(line)),
  }));
}

/** How one rule fares on one recording. */
function trial(rule: Rule, events: TraceEvent[]) {
  const model = new Model(events);
  const end = structuredClone(model.stateAt(model.length));
  let applied = 0;
  let early = 0;
  let failure = '';
  for (let step = 0; step <= model.length; step++) {
    const [finding] = inspect([rule], model.stateAt(step), end, model.eventAt(step));
    if (!finding.applies) continue;
    // A loop invariant is held to account at the top of its loop only, and at the end of the run.
    if (finding.between && step < model.length) continue;
    applied++;
    // Something to say while there is still most of a third of the run to go.
    if (finding.covers >= 2 && step <= model.length * 0.7) early++;
    if (!finding.holds && !failure) failure = `step ${step} of ${model.length}: ${finding.broken}`;
  }
  return { applied, early, failure };
}

describe('the invariants of the catalog', () => {
  const report = process.env.INVARIANT_REPORT;
  for (const [topic, list] of Object.entries(rules)) {
    it(`${topic}: holds at every step, and says something before the end`, () => {
      const runs = recordings(topic);
      expect(runs.length).toBeGreaterThan(0);
      list.forEach((rule, k) => {
        const trials = runs.map((run) => ({ input: run.input, ...trial(rule, run.events) }));
        const failed = trials.filter((t) => t.failure);
        const speaks = trials.some((t) => t.early > 0);
        if (report) {
          console.log(`${failed.length === 0 && speaks ? 'ok  ' : 'BAD '} ${topic} #${k} ${rule.check} ${rule.where ?? `${rule.from ?? ''}..${rule.to ?? ''}`} | ${trials.map((t) => `${t.input}:${t.applied}/${t.early}${t.failure ? ` FAIL ${t.failure}` : ''}`).join(' | ')}`);
          return;
        }
        expect(failed.map((t) => `${t.input}: ${t.failure}`), `${topic}: "${rule.says}"`).toEqual([]);
        expect(speaks, `${topic}: "${rule.says}" never covers two things before the last third of any run`).toBe(true);
        expect(rule.says.length, `${topic}: a rule needs its sentence`).toBeGreaterThan(10);
      });
    });
  }
});

describe('checking a rule', () => {
  const sort: TraceEvent[] = [
    { op: 'array.new', id: 'a', values: [3, 1, 2] },
    { op: 'array.range', id: 'a', name: 'prefix', lo: 0, hi: 0 },
    { op: 'array.swap', id: 'a', i: 0, j: 1 },
    { op: 'array.range', id: 'a', name: 'prefix', lo: 0, hi: 1 },
    { op: 'array.pointer', id: 'a', name: 'i', i: 2 },
    { op: 'var', name: 'target', value: 2 },
    { op: 'array.swap', id: 'a', i: 1, j: 2 },
    { op: 'array.mark', id: 'a', i: 0, state: 'done' },
  ];
  const model = new Model(sort);
  const end = structuredClone(model.stateAt(sort.length));
  const at = (rule: Rule, step: number) => inspect([rule], model.stateAt(step), end)[0];

  it('reads positions from pointers, ranges, variables and the length', () => {
    const state = model.stateAt(6);
    const a = state.structures.a as never;
    expect(resolve('prefix.hi', a, state)).toBe(1);
    expect(resolve('prefix.hi + 1', a, state)).toBe(2);
    expect(resolve('i - 1', a, state)).toBe(1);
    expect(resolve('last', a, state)).toBe(2);
    expect(resolve('size', a, state)).toBe(3);
    expect(resolve('target', a, state)).toBe(2);
    expect(resolve('7', a, state)).toBe(7);
    expect(resolve('nowhere', a, state)).toBeNull();
  });

  it('does not apply until what it names is on the stage', () => {
    const rule: Rule = { says: 'The prefix is in order', check: 'sorted', on: 'a', from: 'prefix.lo', to: 'prefix.hi' };
    expect(at(rule, 1).applies).toBe(false);
    expect(at(rule, 2)).toMatchObject({ applies: true, holds: true, covers: 1 });
    expect(at(rule, 4)).toMatchObject({ applies: true, holds: true, covers: 2 });
  });

  it('says what broke a rule that does not hold', () => {
    const rule: Rule = { says: 'The whole array is in order', check: 'sorted', on: 'a' };
    const found = at(rule, 1);
    expect(found.holds).toBe(false);
    expect(found.broken).toBe('a[0] = 3 is larger than a[1] = 1');
    expect(at(rule, 7).holds).toBe(true);
  });

  it('knows where the run ends, for a rule about final places', () => {
    const rule: Rule = { says: 'A bar marked Final is where it ends', check: 'final', on: 'a', where: 'done' };
    expect(at(rule, 8)).toMatchObject({ applies: true, holds: true, covers: 1 });
    expect(at({ ...rule, where: undefined, from: '0', to: '0' }, 1).broken).toContain('the run ends with 1 there');
  });

  it('compares a stretch with a value, and looks for a target', () => {
    expect(at({ says: 'Left of i is below a[i]', check: 'compare', on: 'a', from: '0', to: 'i - 1', rel: '<', than: '@i' }, 7).holds).toBe(true);
    expect(at({ says: 'Left of i is below a[i]', check: 'compare', on: 'a', from: '0', to: 'i - 1', rel: '<', than: '@i' }, 6).holds).toBe(false);
    const search: Rule = { says: 'If the target is anywhere, it is in the prefix', check: 'contains', on: 'a', from: 'prefix.lo', to: 'prefix.hi', what: 'target' };
    expect(at(search, 6).holds).toBe(false);
    expect(at({ ...search, from: '0', to: 'last' }, 6).holds).toBe(true);
  });

  it('gives the stretches a rule covers, and how it stands', () => {
    const state = model.stateAt(7);
    const [whole] = inspect([{ says: 'All in order', check: 'sorted', on: 'a', name: 'in order' }], state, end);
    expect(whole.spans).toEqual([{ id: 'a', lo: 0, hi: 2, name: 'in order' }]);
    expect(tone(whole)).toBe('holds');
    const loop: Rule = { says: 'The prefix is in order', check: 'sorted', on: 'a', from: '0', to: 'prefix.hi + 1', checked: 'prefix' };
    // Step 4 sets the range the rule is promised at; step 5 is inside the loop.
    expect(tone(inspect([loop], model.stateAt(4), end, model.eventAt(4))[0])).toBe('broken');
    expect(tone(inspect([loop], model.stateAt(5), end, model.eventAt(5))[0])).toBe('between');
  });
});
