// Tests for the tracer library itself: Prng and fmath against the shared vectors, the events
// in spec/tracer-vectors.json, and the structures' own behaviour.

import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { test } from 'node:test';
import { Prng, Tracer, fmath, toJson } from '#algoviz';
import { loadTopic, topicUrl } from '../algoviz/topics.ts';

const SPEC = new URL('../../../spec/', import.meta.url);

function spec(name: string): any {
  return JSON.parse(readFileSync(new URL(name, SPEC), 'utf-8'));
}

/** A tracer writing to memory, and the events it wrote so far. */
function recording(): { t: Tracer; events: () => Record<string, any>[] } {
  const lines: string[] = [];
  const t = new Tracer({ write: (text) => lines.push(text) });
  return { t, events: () => lines.map((line) => JSON.parse(line)) };
}

test('Prng matches the shared vectors', () => {
  const vectors = spec('prng-vectors.json').vectors;
  assert.ok(vectors.length > 0);
  for (const vector of vectors) {
    const seed = BigInt(vector.seed);
    const a = new Prng(seed);
    assert.deepEqual(vector.next_u64.map(() => a.nextU64().toString()), vector.next_u64);
    const b = new Prng(seed);
    assert.deepEqual(vector.next_int_100.map(() => b.nextInt(100)), vector.next_int_100);
    const c = new Prng(seed);
    assert.deepEqual(vector.next_double.map(() => c.nextDouble()), vector.next_double);
    const items = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9];
    new Prng(seed).shuffle(items);
    assert.deepEqual(items, vector.shuffle_0_to_9);
    const g = new Prng(seed);
    assert.deepEqual(vector.next_gaussian.map(() => g.nextGaussian()), vector.next_gaussian);
  }
  // A seed may also be a plain number, and negative seeds wrap as in the other languages.
  assert.equal(new Prng(42).nextU64(), new Prng(42n).nextU64());
  assert.equal(new Prng(-1).nextU64(), new Prng(18446744073709551615n).nextU64());
});

test('fmath matches the shared vectors bit for bit', () => {
  const functions = spec('fmath-vectors.json').functions as Record<string, [number, number][]>;
  const all: Record<string, (x: number) => number> = {
    exp: fmath.exp,
    log: fmath.log,
    sin: fmath.sin,
    cos: fmath.cos,
    tanh: fmath.tanh,
    sigmoid: fmath.sigmoid,
  };
  assert.deepEqual(Object.keys(functions).sort(), Object.keys(all).sort());
  for (const [name, cases] of Object.entries(functions)) {
    assert.ok(cases.length > 0);
    for (const [x, expected] of cases) {
      assert.ok(Object.is(all[name](x), expected), `${name}(${x}) = ${all[name](x)}, expected ${expected}`);
    }
  }
});

/** The calls behind spec/tracer-vectors.json, as every library's test makes them. */
function record(t: Tracer): void {
  const g = t.emptyGraph('history', true, 'layers');
  const a = g.addNode('A');
  const b = g.addNode('B', 0.5, 0.25);
  g.addEdge(a, b);
  const c = g.addNode('C');
  g.addEdge(b, c, 2.5);
  g.addEdge(a, c);
  g.removeEdge(a, b);
  assert.equal(g.size(), 3);
  assert.deepEqual(g.edges(), [
    { u: 1, v: 2, weight: 2.5 },
    { u: 0, v: 2, weight: 1 },
  ]);
  assert.deepEqual([...g.neighbors(a)], [2]);

  const h = t.graph('h', { directed: false, nodes: [{ label: 'X' }, { label: 'Y' }], edges: [[0, 1]] }, 'layers-down');
  h.removeEdge(1, 0);
  assert.deepEqual(h.edges(), []);

  const chart = t.plot('chart', ['cost', 'queue'], 'step', 'size', { logY: true, yRange: [1, 1000], steps: ['queue'] });
  chart.add('queue', 1, 4);
  chart.reference('budget', 250.5);
  chart.reference('budget', null);

  const plane = t.plane('region', { x_min: 0, x_max: 1, y_min: 0, y_max: 1 });
  plane.setField(2, 2, (x, y) => x + y, false, 0, 4);
  plane.path('box', [[0.25, 0.25], [0.75, 0.25], [0.75, 0.75]], false, 'tree', true);

  const q = t.symbolQueue('ready');
  q.push('P1');
  q.push('P2');
  assert.equal(q.pop(), 'P1');
  const words = t.symbolList('words');
  words.append('cat');
  const jobs = t.symbolPriorityQueue('jobs');
  jobs.push('b', 2);
  jobs.push('a', 2);
  jobs.push('c', 1);
  assert.equal(jobs.pop(), 'c');
  assert.equal(jobs.pop(), 'a');

  const counts = t.labelledArray('counts', [3, 0, 2], ['a', 'b', 'c']);
  counts.swap(0, 2);
}

test('new events match the shared vectors', () => {
  const { t, events } = recording();
  record(t);
  const actual = events();
  for (const event of actual) {
    assert.ok(event.line > 0);
    delete event.line;
  }
  // Key order is part of the check, as in the other libraries' tests.
  assert.deepEqual(
    actual.map((e) => Object.keys(e)),
    spec('tracer-vectors.json').events.map((e: object) => Object.keys(e)),
  );
  assert.deepEqual(actual, spec('tracer-vectors.json').events);
});

test('existing calls are unchanged', () => {
  const { t, events } = recording();
  t.array('a', [1, 2]);
  t.graph('g', { nodes: [{ label: 'A' }], edges: [] });
  t.plot('p', ['s'], null, null);
  const plane = t.plane('q', { x_min: 0, x_max: 1, y_min: 0, y_max: 1 });
  plane.setField(2, 2, (x) => x);
  plane.path('l', [[0, 0], [1, 1]]);
  assert.deepEqual(
    events().map((e) => Object.keys(e)),
    [
      ['op', 'id', 'values', 'line'],
      ['op', 'id', 'directed', 'nodes', 'edges', 'line'],
      ['op', 'id', 'series', 'x_label', 'y_label', 'line'],
      ['op', 'id', 'x_min', 'x_max', 'y_min', 'y_max', 'x_label', 'y_label', 'line'],
      ['op', 'id', 'cols', 'rows', 'values', 'relief', 'line'],
      ['op', 'id', 'name', 'points', 'closed', 'state', 'line'],
    ],
  );
});

test('misuse is refused', () => {
  const t = Tracer.none();
  assert.throws(() => t.labelledArray('a', [1, 2], ['x']));
  assert.throws(() => t.plot('p', ['s'], null, null, { steps: ['t'] }));
  const g = t.emptyGraph('g', false);
  g.addNode('A');
  assert.throws(() => g.removeEdge(0, 0));
  const pegs = t.pegs('towers', ['A', 'B', 'C'], 2);
  assert.throws(() => pegs.move(1, 0));
  pegs.move(0, 1);
  assert.throws(() => pegs.move(0, 1));
});

test('events carry the line of the call in the topic', () => {
  const { t, events } = recording();
  const a = t.array('a', [3, 1, 2]);
  assert.ok(a.less(1, 0));
  a.swap(0, 1);
  assert.deepEqual(a.toArray(), [1, 3, 2]);
  const lines = events().map((e) => e.line);
  assert.deepEqual(
    events().map((e) => e.op),
    ['array.new', 'array.compare', 'array.swap'],
  );
  // The three calls are on consecutive lines of this file.
  assert.equal(lines[1] - lines[0], 1);
  assert.equal(lines[2] - lines[1], 1);
});

test('a disabled tracer still works', () => {
  const t = Tracer.none();
  assert.equal(t.enabled, false);
  const a = t.array('a', [2, 1]);
  a.swap(0, 1);
  assert.deepEqual(a.toArray(), [1, 2]);
});

test('pause and resume skip events', () => {
  const { t, events } = recording();
  const a = t.array('a', [2, 1]);
  t.pause();
  a.swap(0, 1);
  t.resume();
  a.mark(0, 'done');
  assert.deepEqual(
    events().map((e) => e.op),
    ['array.new', 'array.mark'],
  );
  assert.deepEqual(a.toArray(), [1, 2]);
});

test('general events', () => {
  const { t, events } = recording();
  t.enter('sort', { lo: 0, hi: 3 });
  t.set('pivot', 7);
  t.set('pivot', null);
  t.note('Done.');
  t.legend('done', 'Alive');
  t.exit();
  const all = events();
  for (const event of all) delete event.line;
  assert.deepEqual(all, [
    { op: 'call', name: 'sort', args: { lo: 0, hi: 3 } },
    { op: 'var', name: 'pivot', value: 7 },
    { op: 'var', name: 'pivot', value: null },
    { op: 'note', text: 'Done.' },
    { op: 'legend', state: 'done', name: 'Alive' },
    { op: 'return' },
  ]);
});

test('grid cells can hold real numbers, text and nothing', () => {
  const { t, events } = recording();
  const g = t.grid('m', { values: [[1, 2.5], [0, null]], row_labels: ['a', 'b'], col_labels: ['x', 'y'] });
  assert.equal(g.getReal(0, 1), 2.5);
  assert.equal(g.value(1, 1), 0);
  g.setReal(1, 0, 1 / 3);
  assert.equal(g.realValue(1, 0), 1 / 3);
  g.clear(0, 0);
  g.setText(0, 1, '∞');
  assert.equal(g.value(0, 1), 0);
  const all = events();
  assert.deepEqual(all[0].values, [[1, 2.5], [0, null]]);
  assert.equal(all[2].value, 1 / 3);
  assert.equal(all[3].value, null);
  assert.equal(all[4].text, '∞');
});

test('a grid map has walls and neighbours in a fixed order', () => {
  const { t, events } = recording();
  const g = t.grid('maze', { cells: ['..#', '...'] });
  assert.equal(g.isWall(0, 2), true);
  assert.deepEqual([...g.neighbors(g.cell(0, 1))], [g.cell(1, 1), g.cell(0, 0)]);
  assert.deepEqual([...g.neighbors(4)], [1, 5, 3]);
  assert.equal(g.row(4), 1);
  assert.equal(g.col(4), 1);
  const all = events();
  assert.deepEqual(all[0].walls, [[0, 2]]);
  assert.equal(all[0].values, null);
  assert.equal(all[0].row_labels, null);
  assert.equal(all[1].op, 'grid.inspect');
});

test('a table grows a row at a time', () => {
  const { t, events } = recording();
  const log = t.table('log', [], ['txn', 'page']);
  assert.equal(log.rows(), 0);
  assert.equal(log.addRow('LSN 1'), 0);
  log.set(0, 1, 7);
  assert.deepEqual([log.rows(), log.value(0, 1)], [1, 7]);
  const all = events();
  assert.equal(all[0].rows, 0);
  assert.deepEqual(all[0].row_labels, []);
  assert.deepEqual([all[1].op, all[1].id, all[1].label], ['grid.add_row', 'log', 'LSN 1']);
  assert.throws(() => log.addRow());
  const plain = t.grid('plain', { values: [[1, 2]] });
  assert.equal(plain.addRow(), 1);
  assert.throws(() => plain.addRow('x'));
});

test('graph edge weights can change', () => {
  const { t, events } = recording();
  const g = t.graph('g', { nodes: [{ label: 'A' }, { label: 'B' }, { label: 'C' }], edges: [[0, 1, 4], [1, 2, 2]] });
  g.setWeight(2, 1, 7);
  assert.equal(g.weight(1, 2), 7);
  assert.equal(g.weight(2, 1), 7);
  assert.deepEqual(g.edges(), [
    { u: 0, v: 1, weight: 4 },
    { u: 1, v: 2, weight: 7 },
  ]);
  g.labelEdge(0, 1, '1/4');
  g.labelEdge(0, 1, null);
  const all = events();
  assert.deepEqual(
    all.slice(1).map((e) => e.op),
    ['graph.weight', 'graph.label', 'graph.label'],
  );
  assert.equal(all[1].weight, 7);
  assert.equal(all[2].text, '1/4');
  assert.equal(all[3].text, null);
  assert.deepEqual(all[0].nodes[0], { label: 'A', x: null, y: null });
});

test('graph neighbours are recorded as they are produced', () => {
  const { t, events } = recording();
  const g = t.graph('g', { directed: false, nodes: [{ label: 'A' }, { label: 'B' }, { label: 'C' }], edges: [[0, 1], [2, 0]] });
  const seen: string[] = [];
  for (const v of g.neighbors(0)) {
    seen.push(`${events().length}:${v}`);
    g.markNode(v, 'visited');
  }
  assert.deepEqual(seen, ['2:1', '4:2']);
  assert.equal(g.label(2), 'C');
});

test('linked nodes', () => {
  const { t, events } = recording();
  const nodes = t.nodes('tree', 'tree');
  const root = nodes.create(5);
  const left = nodes.create(3, 'three');
  root.left = left;
  assert.equal(root.left, left);
  assert.equal(root.right, null);
  assert.equal(root.value, 5);
  left.value = 4;
  assert.equal(left.peek(), 4);
  root.setChild('x', null);
  nodes.pointer('cur', root);
  nodes.pointer('cur', null);
  nodes.drop('cur');
  const keys = nodes.createKeys([10, 20]);
  assert.equal(keys.key(1), 20);
  keys.setKeys([10, 15, 20]);
  keys.setChildren([root, left]);
  assert.equal(keys.childAt(1), left);
  assert.equal(keys.keyCount(), 3);
  root.colour('red');
  root.note('h=2');
  root.mark('done');
  nodes.free(left);
  const all = events();
  for (const event of all) delete event.line;
  assert.deepEqual(all, [
    { op: 'nodes.new', id: 'tree', layout: 'tree' },
    { op: 'nodes.add', id: 'tree', node: 0, value: 5, label: null },
    { op: 'nodes.add', id: 'tree', node: 1, value: 3, label: 'three' },
    { op: 'nodes.link', id: 'tree', node: 0, field: 'left', to: 1 },
    { op: 'nodes.read', id: 'tree', node: 0 },
    { op: 'nodes.value', id: 'tree', node: 1, value: 4 },
    { op: 'nodes.link', id: 'tree', node: 0, field: 'x', to: null },
    { op: 'nodes.pointer', id: 'tree', name: 'cur', node: 0 },
    { op: 'nodes.pointer', id: 'tree', name: 'cur', node: null },
    { op: 'nodes.drop', id: 'tree', name: 'cur' },
    { op: 'nodes.add', id: 'tree', node: 2, keys: [10, 20] },
    { op: 'nodes.read', id: 'tree', node: 2, i: 1 },
    { op: 'nodes.keys', id: 'tree', node: 2, keys: [10, 15, 20] },
    { op: 'nodes.children', id: 'tree', node: 2, children: [0, 1] },
    { op: 'nodes.colour', id: 'tree', node: 0, colour: 'red' },
    { op: 'nodes.note', id: 'tree', node: 0, text: 'h=2' },
    { op: 'nodes.mark', id: 'tree', node: 0, state: 'done' },
    { op: 'nodes.free', id: 'tree', node: 1 },
  ]);
});

test('buckets can be labelled', () => {
  const { t, events } = recording();
  const plain = t.buckets('plain', 2);
  t.buckets('holes', 2, ['30', '31']);
  plain.put(1, 7);
  plain.put(1, 9, 90, 'nine');
  assert.equal(plain.key(1, 1), 9);
  assert.equal(plain.value(1, 1), 90);
  plain.setValue(1, 0, 70);
  plain.remove(1, 0);
  assert.equal(plain.size(1), 1);
  plain.resize(4);
  assert.equal(plain.count(), 4);
  const all = events();
  assert.ok(!('labels' in all[0]));
  assert.deepEqual(all[1].labels, ['30', '31']);
  assert.deepEqual([all[2].value, all[2].label], [null, null]);
  assert.deepEqual([all[3].value, all[3].label], [90, 'nine']);
});

test('text can be edited in place', () => {
  const { t, events } = recording();
  const s = t.text('s', 'AB C');
  s.set(1, 'X');
  s.insert(0, '>>');
  s.remove(2, 2);
  s.splice(0, 2, 'ok');
  assert.equal(s.toString(), 'ok C');
  s.clear();
  assert.equal(s.size(), 0);
  const splices = events().filter((e) => e.op === 'text.splice');
  assert.deepEqual(
    splices.map((e) => [e.i, e.count, e.text]),
    [
      [1, 1, 'X'],
      [0, 0, '>>'],
      [2, 2, ''],
      [0, 2, 'ok'],
      [0, 4, ''],
    ],
  );
});

test('a symbol stack holds strings', () => {
  const { t, events } = recording();
  const s = t.symbolStack('operators');
  s.push('+');
  s.push('(');
  assert.equal(s.top(), '(');
  assert.equal(s.pop(), '(');
  assert.equal(s.size(), 1);
  assert.equal(s.empty(), false);
  const all = events();
  assert.deepEqual(all[0], { op: 'seq.new', id: 'operators', kind: 'stack', of: null, line: all[0].line });
  assert.deepEqual(
    all.slice(1, 3).map((e) => e.value),
    ['+', '('],
  );
});

test('a priority queue breaks ties by value, then by order of arrival', () => {
  const t = Tracer.none();
  const pq = t.priorityQueue('pq');
  pq.push(5, 1.5);
  pq.push(3, 1.5);
  pq.push(9, 0.5);
  pq.push(3, 1.5);
  assert.equal(pq.minPriority(), 0.5);
  assert.deepEqual([pq.pop(), pq.pop(), pq.pop(), pq.pop()], [9, 3, 3, 5]);
});

test('two kinds of structure cannot share an id', () => {
  const t = new Tracer({ write: () => {} });
  t.grid('forest', { cells: ['..', '..'] });
  assert.throws(() => t.plot('forest', ['trees'], 'generation', 'cells'), /already used by a grid/);
});

test('plane, plot and net events', () => {
  const { t, events } = recording();
  const p = t.plane('p', { x_min: -1, x_max: 1, y_min: 0, y_max: 2, x_label: 'x', y_label: 'y' });
  const a = p.add(0.5, 1);
  const b = p.add(0, 0, 'c', 'diamond');
  p.move(a, 0.25, 1.5);
  p.mark(a, 'active');
  p.markAll([a, b], 'done');
  p.group(a, 2);
  p.group(a, null);
  p.probe(a);
  p.pair(a, b);
  p.extend('trail', 0, 1);
  p.remove(b);
  p.removeAll([a]);
  p.setField(3, 2, (x, y) => x * y, true);
  assert.deepEqual([p.xMin(), p.xMax(), p.yMin(), p.yMax(), p.x(a), p.y(a)], [-1, 1, 0, 2, 0.25, 1.5]);
  const net = t.net('net', [2, 1], ['a', 'b'], null);
  net.setWeights(1, [[0.5, -0.5]], [0.1]);
  net.activate(0, [1, 0]);
  net.error(1, [0.25]);
  net.clear();
  const chart = t.plot('error', ['train'], 'epoch', null);
  chart.add('train', 1, 0.5);
  const all = events();
  for (const event of all) delete event.line;
  assert.deepEqual(all[1], { op: 'plane.add', id: 'p', point: 0, x: 0.5, y: 1, label: null, shape: 'dot' });
  assert.deepEqual(all[13], {
    op: 'plane.field',
    id: 'p',
    cols: 3,
    rows: 2,
    values: [0, 0, 0, -2, 0, 2], // -0 is written as 0
    relief: true,
  });
  assert.deepEqual(all[15], { op: 'net.weights', id: 'net', layer: 1, weights: [[0.5, -0.5]], biases: [0.1] });
  assert.deepEqual(all[19], { op: 'plot.new', id: 'error', series: ['train'], x_label: 'epoch', y_label: null });
});

test('JSON is written as the other languages write it', () => {
  assert.equal(toJson({ a: [1, -2, 0.1, 1e-7, 2 ** 53], s: 'q"\\\n\u0001é', n: null, b: true }), '{"a":[1,-2,0.1,1e-7,9007199254740992],"s":"q\\"\\\\\\n\\u0001é","n":null,"b":true}');
  assert.equal(toJson(12345678901234567890n), '12345678901234567890');
  assert.throws(() => toJson(Number.NaN));
  assert.throws(() => toJson(Infinity));
});

test('the runner finds topics by id', async () => {
  assert.ok(topicUrl('sorting/quicksort').pathname.endsWith('/impl/typescript/topics/sorting/quicksort.ts'));
  assert.throws(() => topicUrl('../etc/passwd'));
  const run = await loadTopic('sorting/quicksort');
  assert.equal(typeof run, 'function');
  await assert.rejects(loadTopic('sorting/no-such-sort'));
});
