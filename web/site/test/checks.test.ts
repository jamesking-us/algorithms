import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';

import { describe, expect, it } from 'vitest';

// @ts-ignore: a script of the build, written without types
import { GROUPS, ROOTS, RULES, due, fingerprints, touches } from '../../scripts/checks.mjs';

const smoke = readFileSync(resolve(__dirname, '../../scripts/smoke.mjs'), 'utf8');
const line = (path: string, hash = 'a'.repeat(40)) => `100644 blob ${hash}\t${path}`;

describe('which browser checks a change touches', () => {
  it('lists every group that smoke.mjs has, and no other but the audit', () => {
    const named = new Set([...smoke.matchAll(/check\(\s*[`'"]([a-z]+): /g)].map((match) => match[1]));
    expect([...named].sort()).toEqual(GROUPS.filter((group: string) => group !== 'audit').sort());
  });

  it('names only groups that exist in its rules', () => {
    for (const [, groups] of RULES) expect(groups.filter((group: string) => !GROUPS.includes(group))).toEqual([]);
  });

  it('counts a file no rule names for every group', () => {
    expect(touches('web/player/src/player.ts')).toEqual(GROUPS);
    expect(touches('web/site/src/pages/topics/[...id].astro')).toEqual(GROUPS);
    expect(touches('web/site/src/pages/something-new/index.astro')).toEqual(GROUPS);
    expect(touches('impl/python/algoviz/sorting/quicksort.py')).toEqual(GROUPS);
    expect(touches('catalog/modules.json')).toEqual(GROUPS);
    expect(touches('web/scripts/checks.mjs')).toEqual(GROUPS);
    expect(touches('web/scripts/audit.mjs')).toEqual(GROUPS);
  });

  it('counts a file outside the site and the algorithms for none', () => {
    expect(ROOTS).toContain('web');
    expect(touches('README.md')).toEqual([]);
    expect(touches('live/src/index.js')).toEqual([]);
    expect(touches('.github/workflows/ci.yml')).toEqual([]);
  });

  it('counts a file with one job for the checks of that job', () => {
    expect(touches('web/player/src/film.ts')).toEqual(['film']);
    expect(touches('catalog/sorting/quicksort/lesson.md')).toEqual(['phone', 'handout', 'audit']);
    expect(touches('web/site/src/pages/about.astro')).toEqual([]);
    expect(touches('web/site/src/pages/join/index.astro')).toEqual(['live']);
    expect(touches('web/scripts/smoke.mjs')).not.toContain('audit');
    expect(touches('web/site/src/styles/site.css')).not.toContain('film');
    expect(touches('web/site/src/styles/site.css')).toContain('phone');
  });

  it('runs a group again only when a file it depends on has changed', () => {
    const before = [line('web/player/src/player.ts'), line('web/player/src/film.ts'), line('catalog/sorting/quicksort/lesson.md'), line('README.md')];
    const passed = fingerprints(before.join('\n'));
    expect(due(passed, {})).toEqual(GROUPS);
    expect(due(passed, passed)).toEqual([]);
    expect(due(passed, passed, true)).toEqual(GROUPS);

    const changed = (path: string) => fingerprints(before.map((entry) => (entry.endsWith(`\t${path}`) ? line(path, 'b'.repeat(40)) : entry)).join('\n'));
    expect(due(changed('README.md'), passed)).toEqual([]);
    expect(due(changed('web/player/src/film.ts'), passed)).toEqual(['film']);
    expect(due(changed('catalog/sorting/quicksort/lesson.md'), passed)).toEqual(['phone', 'handout', 'audit']);
    expect(due(changed('web/player/src/player.ts'), passed)).toEqual(GROUPS);
    // A file that is new, or gone, counts as a change too.
    expect(due(fingerprints([...before, line('web/site/src/pages/join/index.astro')].join('\n')), passed)).toEqual(['live']);
    expect(due(fingerprints(before.slice(1).join('\n')), passed)).toEqual(GROUPS);
    // A group that failed is not written down, and is run again.
    expect(due(passed, { ...passed, film: undefined })).toEqual(['film']);
  });
});
