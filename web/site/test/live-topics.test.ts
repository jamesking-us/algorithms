import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';
import { expect, it } from 'vitest';
import { topics } from '../src/lib/catalog';

// The service gives points only for the topics in its own list, which it cannot read from the catalog itself.
it('the service gives points for every topic in the catalog, and for no other', () => {
  const listed = JSON.parse(readFileSync(resolve(process.cwd(), '../live/src/topics.json'), 'utf-8'));
  expect(listed, 'live/src/topics.json is out of date: run `node live/scripts/topics.mjs` and commit it').toEqual(topics().map((topic) => topic.id).sort());
});
