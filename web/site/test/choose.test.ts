import { describe, expect, it } from 'vitest';

import { choices, topics } from '../src/lib/catalog';
import { search, titled, words } from '../src/lib/choose';

const groups = choices();
const needs = groups.flatMap((group) => group.needs);
const titles = new Map(topics().map((topic) => [topic.id, topic.title]));
const ready = titled(groups, (id) => titles.get(id)!).flatMap((group) => group.needs);

/** A text ends where a sentence does, and holds no more sentences than it should. */
const sentences = (text: string) => (text.match(/[.?!](?=\s|$)/g) ?? []).length;

describe('the needs of catalog/choose.json', () => {
  it('has 90 to 110 needs in 10 to 14 groups', () => {
    expect(groups.length).toBeGreaterThanOrEqual(10);
    expect(groups.length).toBeLessThanOrEqual(14);
    expect(needs.length).toBeGreaterThanOrEqual(90);
    expect(needs.length).toBeLessThanOrEqual(110);
    for (const group of groups) {
      expect(group.needs.length, group.title).toBeGreaterThan(0);
      expect(sentences(group.blurb), group.title).toBe(1);
    }
  });

  it('gives every need an id of its own, in lower case with hyphens', () => {
    for (const need of needs) expect(need.id).toMatch(/^[a-z0-9]+(-[a-z0-9]+)*$/);
    expect(new Set(needs.map((need) => need.id)).size).toBe(needs.length);
    expect(new Set(needs.map((need) => need.need)).size).toBe(needs.length);
  });

  it('names only topics that are in the catalog, two to five for a need and none twice', () => {
    for (const need of needs) {
      const ids = need.picks.map((pick) => pick.topic);
      expect(ids.filter((id) => !titles.has(id)), need.id).toEqual([]);
      expect(ids.length, need.id).toBeGreaterThanOrEqual(2);
      expect(ids.length, need.id).toBeLessThanOrEqual(5);
      expect(new Set(ids).size, need.id).toBe(ids.length);
    }
  });

  it('says each thing in a sentence or two, as plain text', () => {
    for (const need of needs) {
      expect(Object.keys(need).filter((key) => !['id', 'need', 'also', 'decides', 'picks', 'avoid'].includes(key)), need.id).toEqual([]);
      expect(need.need, need.id).toMatch(/^[A-Z][^.]*$/);
      expect(need.also.length, need.id).toBeGreaterThanOrEqual(2);
      expect(need.also.length, need.id).toBeLessThanOrEqual(6);
      expect(sentences(need.decides), need.id).toBe(1);
      if (need.avoid !== undefined) expect(sentences(need.avoid), need.id).toBe(1);
      for (const pick of need.picks) {
        expect(sentences(pick.when), `${need.id}: ${pick.topic}`).toBeGreaterThanOrEqual(1);
        expect(sentences(pick.when), `${need.id}: ${pick.topic}`).toBeLessThanOrEqual(2);
      }
      for (const text of [need.need, need.decides, need.avoid ?? '', ...need.also, ...need.picks.map((pick) => pick.when)]) {
        expect(text, need.id).not.toMatch(/[`_]|\*\*|\]\(|\s{2}|^\s|\s$/);
      }
    }
  });
});

describe('searching the needs', () => {
  // What a person would type, the need meant, and how far down it may be.
  const cases: [query: string, id: string, within: number][] = [
    ['top k largest', 'top-k', 1],
    ['ten largest values of a stream', 'top-k', 3],
    ['autocomplete', 'prefix-search', 1],
    ['shortest path negative weights', 'negative-weights', 1],
    ['shortest path', 'cheapest-path', 3],
    ['dedupe', 'membership', 1],
    ['have I seen this before', 'membership', 1],
    ['remove duplicates from a list', 'membership', 1],
    ['key value lookup', 'lookup-by-key', 3],
    ['median of a stream', 'running-median', 1],
    ['kth largest', 'kth-largest', 1],
    ['k-th largest', 'kth-largest', 1],
    ['sort a file too big for memory', 'external-sort', 1],
    ['sort', 'sort-in-memory', 1],
    ['which cache entry to evict', 'cache-eviction', 1],
    ['LRU', 'cache-eviction', 1],
    ['travelling salesman', 'round-trip', 1],
    ['knapsack', 'fill-a-budget', 1],
    ['coin change', 'exact-total', 1],
    ['spelling correction', 'edit-distance', 1],
    ['convex hull', 'outline-of-points', 1],
    ['nearest neighbor', 'nearest-point', 3],
    ['count unique visitors', 'count-distinct', 1],
    ['minimize a function', 'minimise-with-slope', 3],
    ['A*', 'goal-estimate', 3],
    ['bloom filter', 'approximate-membership', 3],
    ['google docs', 'concurrent-edits', 1],
    ['p99 latency', 'percentiles', 1],
    ['course schedule', 'dependency-order', 1],
    ['number of islands', 'connectivity', 1],
    ['sudoku', 'puzzle-with-rules', 1],
    ['meeting rooms', 'meeting-rooms', 1],
    ['sharding', 'spread-keys', 1],
    ['vector database', 'similar-vectors', 1],
    ['spam filter', 'classify', 1],
    ['longest common substring', 'longest-common-part', 1],
    ['compress a file', 'compression', 1],
    ['find the k smallest numbers', 'k-smallest', 1],
    ['range sum with updates', 'range-sum', 3],
    ['two people edit the same document', 'concurrent-edits', 3],
  ];
  it.each(cases)('%s: %s', (query, id, within) => {
    const found = search(ready, query).slice(0, within).map((need) => need.id);
    expect(found).toContain(id);
    // The file as it is, with no titles, serves nearly as well: the ids of the topics are searched too.
    expect(search(needs, query).slice(0, 3).map((need) => need.id)).toContain(id);
  });

  it('gives everything in the order of the file when nothing is asked', () => {
    for (const query of ['', '   ', '?!', 'how do I']) expect(search(needs, query)).toEqual(needs);
  });

  it('shows near needs too when one is named in full', () => {
    const found = search(ready, 'shortest path').map((need) => need.id);
    for (const id of ['cheapest-path', 'fewest-steps', 'negative-weights', 'all-pairs']) expect(found).toContain(id);
  });

  it('gives nothing for words no need has', () => {
    expect(search(ready, 'zzzz qqqq')).toEqual([]);
    expect(search(ready, 'bouillabaisse')).toEqual([]);
  });

  it('finds a need while its word is still being typed', () => {
    for (const query of ['au', 'auto', 'autocomp']) expect(search(ready, query).map((need) => need.id)).toContain('prefix-search');
  });

  it('finds every need by its own line and by each of its other names', () => {
    for (const need of needs) {
      expect(search(ready, need.need)[0].id, need.need).toBe(need.id);
      for (const name of need.also) expect(search(ready, name).slice(0, 3).map((found) => found.id), name).toContain(need.id);
    }
  });

  it('takes case, punctuation and small words as nothing', () => {
    expect(words('How do I find the SHORTEST path?!')).toEqual(['find', 'shortest', 'path']);
    expect(search(ready, 'Shortest PATH, negative weights?')).toEqual(search(ready, 'shortest path negative weights'));
  });

  it('leaves the needs it is given as they were', () => {
    const before = JSON.stringify(needs);
    search(needs, 'heap');
    expect(JSON.stringify(needs)).toBe(before);
    expect(titled(groups, () => 'A title')[0].needs[0].picks[0].title).toBe('A title');
    expect(groups[0].needs[0].picks[0].title).toBeUndefined();
  });
});
