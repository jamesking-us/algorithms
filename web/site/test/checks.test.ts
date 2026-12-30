import { readFileSync } from 'node:fs';
import { resolve } from 'node:path';

import { describe, expect, it } from 'vitest';

// @ts-ignore: a script of the build, written without types
import { GROUPS, ROOTS, RULES, SAMPLE, due, fingerprints, sampled, shares, touches } from '../../scripts/checks.mjs';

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

  it('counts a file outside the site, the algorithms and the service for none', () => {
    expect(ROOTS).toContain('web');
    expect(touches('README.md')).toEqual([]);
    expect(touches('live/src/index.js')).toEqual(['live', 'account']);
    expect(touches('docs/notes.md')).toEqual([]);
    expect(touches('.github/workflows/ci.yml')).toEqual([]);
  });

  it('counts a file with one job for the checks of that job', () => {
    expect(touches('web/player/src/film.ts')).toEqual(['film']);
    expect(touches('catalog/sorting/quicksort/lesson.md')).toEqual(['phone', 'handout', 'audit']);
    expect(touches('web/site/src/pages/about.astro')).toEqual([]);
    expect(touches('web/site/src/pages/join/index.astro')).toEqual(['live']);
    expect(touches('web/site/src/pages/me/index.astro')).toEqual(['me', 'share', 'account', 'challenge', 'phone']);
    expect(touches('web/site/src/pages/badge/[id].astro')).toEqual(['share']);
    expect(touches('web/site/src/components/Share.astro')).toContain('share');
    for (const path of ['catalog/choose.json', 'web/site/src/lib/choose.ts', 'web/site/src/pages/choose/index.astro', 'web/site/src/pages/choose.json.ts']) {
      expect(touches(path), path).toEqual(['choose']);
    }
    for (const path of ['web/site/src/lib/agents.ts', 'web/site/src/pages/agents/index.astro', 'web/site/src/pages/agents/topics/[...id].json.ts', 'web/site/src/pages/llms.txt.ts']) {
      expect(touches(path), path).toEqual(['agents']);
    }
    expect(touches('mcp/src/tools.js')).toEqual([]);
    expect(touches('web/site/src/lib/badges.ts')).toContain('me');
    expect(touches('web/scripts/smoke.mjs')).not.toContain('audit');
    expect(touches('web/site/src/styles/site.css')).not.toContain('film');
    expect(touches('web/site/src/styles/site.css')).toContain('phone');
  });

  it('runs a group again only when a file it depends on has changed', () => {
    const before = [line('web/player/src/player.ts'), line('web/player/src/film.ts'), line('catalog/sorting/quicksort/topic.json'), line('catalog/sorting/quicksort/lesson.md'), line('README.md')];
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

  it('reads smoke.mjs group by group', () => {
    const own = shares(smoke);
    // Every line is in the shared part or in some group's part, and every group has checks of its own.
    for (const group of GROUPS.filter((name: string) => name !== 'audit')) expect(own[group], group).toContain(`${group}: `);
    expect(own.shared).toContain('async function check(');
    expect(own.shared).not.toMatch(/check\(\s*[`'"][a-z]+: /);
    const lines = (text: string) => text.split('\n').filter((entry) => entry.trim() !== '');
    const kept = new Set(Object.values(own as Record<string, string>).flatMap(lines));
    expect(lines(smoke).filter((entry) => !kept.has(entry))).toEqual([]);

    const tree = [line('web/scripts/smoke.mjs'), line('web/player/src/player.ts')].join('\n');
    const passed = fingerprints(tree, smoke);
    // A change inside one check touches its group; a change to a helper they share touches every group but the audit.
    const film = smoke.replace("'film: recorded as it plays", "'film: recorded, as it plays");
    expect(film).not.toBe(smoke);
    expect(due(fingerprints(tree, film), passed)).toEqual(['film']);
    const helper = smoke.replace('function expect(condition, message) {', 'function expect(condition, message) {\n  void 0;');
    expect(helper).not.toBe(smoke);
    expect(due(fingerprints(tree, helper), passed)).toEqual(GROUPS.filter((name: string) => name !== 'audit'));
    // A new check of a group is a change to that group alone.
    expect(due(fingerprints(tree, `${smoke}\nawait check('map: something new', async () => {});\n`), passed)).toEqual(['map']);
  });

  it('counts a lesson for the audit only when the audit looks at its topic', () => {
    const ids = Array.from({ length: 60 }, (_, k) => `module/topic-${String(k).padStart(2, '0')}`);
    expect(sampled(ids)).toEqual(['module/topic-00', 'module/topic-25', 'module/topic-50']);
    expect(SAMPLE).toBe(25);
    const tree = (changed = '') => ids.flatMap((id) => [line(`catalog/${id}/topic.json`), line(`catalog/${id}/lesson.md`, id === changed ? 'b'.repeat(40) : undefined)]).join('\n');
    const passed = fingerprints(tree());
    expect(due(fingerprints(tree('module/topic-25')), passed)).toEqual(['phone', 'handout', 'audit']);
    expect(due(fingerprints(tree('module/topic-26')), passed)).toEqual(['phone', 'handout']);
  });
});
