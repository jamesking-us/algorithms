// The TypeScript a reader edits is run by ts-record.ts. Given a topic's own source it has to record
// just what the topic's golden traces hold.

import { existsSync, readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { describe, expect, test } from 'vitest';

import { lineIn, recordTypeScript } from '../src/ts-record';

const ROOT = join(__dirname, '..', '..', '..');
const CATALOG = join(ROOT, 'catalog');

const topics = readdirSync(CATALOG, { withFileTypes: true })
  .filter((entry) => entry.isDirectory())
  .flatMap((module) => readdirSync(join(CATALOG, module.name)).map((name) => `${module.name}/${name}`))
  .filter((id) => existsSync(join(CATALOG, id, 'golden')));

/** −0 and 0 are one number: a trace may write either. */
const plain = (events: unknown) => JSON.parse(JSON.stringify(events));

const sourceOf = (id: string) => readFileSync(join(ROOT, 'impl', 'typescript', 'topics', `${id}.ts`), 'utf-8');

test.each(topics)('%s records its golden traces', async (id) => {
  const source = sourceOf(id);
  const size = source.split('\n').length;
  for (const file of readdirSync(join(CATALOG, id, 'golden')).filter((name) => name.endsWith('.jsonl'))) {
    const data = JSON.parse(readFileSync(join(CATALOG, id, 'inputs', file.replace(/\.jsonl$/, '.json')), 'utf-8'));
    const golden = plain(readFileSync(join(CATALOG, id, 'golden', file), 'utf-8').split('\n').filter(Boolean).slice(1).map((row) => JSON.parse(row)));
    for (const event of golden) delete event.line;
    const result = await recordTypeScript(id, data, source);
    expect(result.error, file).toBeUndefined();
    expect(plain(result.bundle?.events), file).toEqual(golden);
    expect(result.bundle?.lines.typescript?.every((line) => line >= 1 && line <= size), `${file}: a line is outside the source`).toBe(true);
  }
});

describe('a reader’s own code', () => {
  const body = (code: string) => `import type { Tracer } from '#algoviz';\n\nexport function run(input: { values: number[] }, t: Tracer): void {\n${code}\n}\n`;
  const run = (source: string) => recordTypeScript('sorting/quicksort', { values: [3, 1, 2] }, source);

  test('gives the line of each step', async () => {
    const { bundle } = await run(body("  const a = t.array('a', input.values);\n  a.swap(\n    0, 1);\n\n  a.get(2);"));
    expect(bundle?.lines.typescript).toEqual([4, 5, 8]);
  });

  test('names the line of an error and keeps the steps before it', async () => {
    const { bundle, error, line } = await run(body("  const a = t.array('a', input.values);\n  a.get(0);\n  a.get(3);"));
    expect(error).toMatch(/^RangeError: index 3 is outside the array/);
    expect(line).toBe(6);
    expect(bundle?.events).toHaveLength(2);
  });

  test('names the line of a mistake in how the code is written', async () => {
    for (const code of ['  const a = ;', '  const a = 1;\n  const a = 2;', '  return 1 +;']) {
      const { error, line } = await run(body(code));
      expect(error).toMatch(/^SyntaxError: [^()]+/);
      expect(line).toBe(code.includes('\n') ? 5 : 4);
    }
  });

  test('stops a loop that never ends', async () => {
    const { bundle, error, line } = await run(body("  const a = t.array('a', input.values);\n  while (true) a.get(0);"));
    expect(error).toMatch(/^More than 20000 steps/);
    expect(line).toBe(5);
    expect(bundle?.events).toHaveLength(20000);
  });

  test('collects what is printed', async () => {
    expect((await run(body("  console.log('n is', input.values.length, input.values);"))).output).toBe('n is 3 [3,1,2]\n');
  });

  test('says so when run is gone or something else is imported', async () => {
    expect((await run('export const x = 1;\n')).error).toMatch(/must keep its exported run/);
    expect((await run("import { readFileSync } from 'node:fs';\nexport function run(): void { readFileSync('x'); }\n")).error).toMatch(/cannot be imported here/);
  });
});

test('finds the line in the stack trace of each browser', () => {
  const blob = 'blob:http://127.0.0.1:44969/3f0c2a1e-9b77-4c0e-8a51-6d1f2b3c4d5e';
  expect(lineIn(`RangeError: no\n    at swap (http://127.0.0.1:44969/_astro/ts-worker.js:9:12)\n    at run (your-code.ts:14:7)`)).toBe(14);
  expect(lineIn(`swap@http://127.0.0.1:44969/_astro/ts-worker.js:9:12\nrun@${blob}:21:7\n${blob}:30:1`)).toBe(21);
  expect(lineIn(`run@blob:https://visualalgorithms.org/3f0c2a1e-9b77-4c0e-8a51-6d1f2b3c4d5e:8:7`)).toBe(8);
  expect(lineIn('at swap (http://127.0.0.1:44969/_astro/ts-worker.js:9:12)')).toBe(0);
  expect(lineIn(undefined)).toBe(0);
});
