// The search by itself, over the real catalog.

import assert from 'node:assert/strict';
import { rank, tokens, topicFields, words } from '../src/find.js';
import { cost } from '../src/tools.js';
import { fromCatalog } from './site.mjs';

const read = fromCatalog('https://example.test');
const topics = JSON.parse(read('/agents/topics.json')).topics;
const needs = JSON.parse(read('/choose.json')).groups.flatMap((group) => group.needs.map((need) => ({ ...need, group: group.title })));

const tests = [];
const test = (name, body) => tests.push({ name, body });
const first = (query, count = 1) => rank(topics, topicFields, query).slice(0, count).map((topic) => topic.id);

test('words are lower case, and C++ and C# keep their signs', () => {
  assert.deepEqual(words('Dijkstra\'s  shortest-path, in C++ & C#!'), ['dijkstra', 's', 'shortest', 'path', 'in', 'c++', 'c#']);
  assert.deepEqual(tokens('What is the best algorithm for sorting?'), ['sorting']);
  // A question made only of small words keeps them, so that it is not a question about nothing.
  assert.deepEqual(tokens('how to do it'), ['how', 'to', 'do', 'it']);
});

test('a topic is found by its name, by another name for it and by its id', () => {
  assert.deepEqual(first('dijkstra'), ['graphs/dijkstra']);
  assert.deepEqual(first('Quicksort'), ['sorting/quicksort']);
  assert.deepEqual(first('binary search'), ['searching/binary-search']);
  assert.deepEqual(first('bloom filter'), ['hashing/bloom-filter']);
  assert.deepEqual(first('lru'), ['linear/lru-cache']);
  assert.deepEqual(first('graphs/bellman-ford'), ['graphs/bellman-ford']);
  // "arraylist" is nowhere in the title or the summary: it is one of the other names.
  assert.ok(first('arraylist', 3).includes('linear/dynamic-array'), `arraylist gives ${first('arraylist', 3)}`);
  assert.ok(first('heaps', 5).includes('trees/binary-heap'), `heaps gives ${first('heaps', 5)}`);
  assert.ok(first('union find disjoint set', 2).includes('hashing/union-find'));
});

test('nonsense finds nothing, and a long question is not matched by one common word', () => {
  assert.deepEqual(first('zzqx'), []);
  assert.deepEqual(rank(topics, topicFields, ''), []);
  const loose = rank(topics, topicFields, 'purple elephants dancing slowly under the binary moon');
  assert.equal(loose.length, 0, `a question with one known word in six matched ${loose.length} topics`);
});

test('a question in a whole sentence still finds its topic', () => {
  assert.ok(first('how do I find the shortest path in a weighted graph', 6).some((id) => /dijkstra|bellman-ford|shortest/.test(id)), `gives ${first('how do I find the shortest path in a weighted graph', 6)}`);
  assert.ok(first('I need to check whether a string of brackets is balanced', 5).some((id) => /bracket|parenthes/.test(id)), `gives ${first('I need to check whether a string of brackets is balanced', 5)}`);
});

test('every need names topics that exist', () => {
  const ids = new Set(topics.map((topic) => topic.id));
  for (const need of needs) for (const pick of need.picks) assert.ok(ids.has(pick.topic), `${need.id} names ${pick.topic}`);
});

test('costs are put in one line', () => {
  assert.equal(cost({ best: 'O(n)', worst: 'O(n²)', space: 'O(1)' }), 'best O(n), worst O(n²), space O(1)');
  assert.equal(cost(undefined), '');
});

let failed = 0;
for (const { name, body } of tests) {
  try {
    await body();
    console.log(`ok    ${name}`);
  } catch (error) {
    failed += 1;
    console.log(`FAIL  ${name}\n      ${String(error.message).split('\n').join('\n      ')}`);
  }
}
console.log(failed ? `${failed} failed` : `all ${tests.length} passed`);
process.exit(failed ? 1 : 0);
