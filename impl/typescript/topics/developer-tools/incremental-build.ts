// Incremental build: after an edit, rebuild only what the edit can have changed. Each target's inputs
// are its own source and the outputs of the targets it depends on. Walk the targets in dependency order;
// if the hash of a target's inputs is the one recorded at the last build, its old output is still right (a
// cache hit), otherwise it is rebuilt. A rebuilt target whose output comes out the same as before changes
// nothing for the targets after it: the early cut-off. The compiler is a stand-in that hashes the source
// without its comments.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

const KEY_WAS = 0; // the columns of the table of hashes
const KEY_IS = 1;
const OUTPUT_WAS = 2;
const OUTPUT_IS = 3;

/** 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. */
function fnv1a(text: string): number {
  let h = 2166136261;
  for (const ch of text) {
    h = (h ^ ch.codePointAt(0)!) >>> 0;
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h;
}

/** Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it. */
function fold16(h: number): number {
  return (h >>> 16) ^ (h % 65536);
}

/** A 16-bit hash as four hexadecimal digits. */
function hex4(h: number): string {
  const digits = '0123456789abcdef';
  let out = '';
  for (let shift = 12; shift > -4; shift -= 4) {
    out += digits[(h >> shift) % 16];
  }
  return out;
}

/** The source as the compiler sees it: without a comment that starts at "#" or the spaces before it. */
function withoutComment(source: string): string {
  let end = source.indexOf('#');
  if (end < 0) {
    end = source.length;
  }
  while (end > 0 && source[end - 1] === ' ') {
    end -= 1;
  }
  return source.slice(0, end);
}

/** The hash of everything a target is built from: its source, byte for byte, and its inputs' outputs. */
function inputHash(source: string, inputs: number[]): number {
  let text = source;
  for (const output of inputs) {
    text += '|' + hex4(output);
  }
  return fold16(fnv1a(text));
}

/** Stand-in for the compiler. The output, here just its hash, depends on the source without its
 * comments and on the outputs of the inputs. */
function compileTarget(source: string, inputs: number[]): number {
  let text = 'out:' + withoutComment(source);
  for (const output of inputs) {
    text += '|' + hex4(output);
  }
  return fold16(fnv1a(text));
}

/** A topological order of the targets: every target comes after the targets it depends on. */
function buildOrder(targets: number, needs: number[][]): number[] {
  const waiting = needs.map((n) => n.length); // how many of its inputs are not yet in the order
  const order: number[] = [];
  for (let v = 0; v < targets; v++) {
    if (waiting[v] === 0) {
      order.push(v);
    }
  }
  let done = 0;
  while (done < order.length) {
    const u = order[done];
    done += 1;
    for (let v = 0; v < targets; v++) {
      if (needs[v].includes(u)) {
        waiting[v] -= 1;
        if (waiting[v] === 0) {
          order.push(v);
        }
      }
    }
  }
  return order;
}

/** Build every target. Return the input hash and the output hash recorded for each. */
function fullBuild(order: number[], needs: number[][], sources: string[]): [number[], number[]] {
  const keys = new Array<number>(sources.length).fill(0);
  const outputs = new Array<number>(sources.length).fill(0);
  for (const v of order) {
    const inputs = needs[v].map((u) => outputs[u]);
    keys[v] = inputHash(sources[v], inputs);
    outputs[v] = compileTarget(sources[v], inputs);
  }
  return [keys, outputs];
}

/** Bring every target up to date after an edit to the source of target `edited`. Return which
 * targets were rebuilt and the output hash of each. With `byTimestamp` the rule is the older one:
 * rebuild a target if its source or any of its inputs is newer than its output. */
function incrementalBuild(g: TracedGraph, table: TracedGrid, order: number[], needs: number[][], sources: string[],
  oldKeys: number[], oldOutputs: number[], edited: number, byTimestamp: boolean): [boolean[], number[]] {
  const n = sources.length;
  const rebuilt = new Array<boolean>(n).fill(false);
  const outputs = [...oldOutputs];
  for (const v of order) {
    g.markNode(v, 'active');
    const inputs: number[] = [];
    let newer = v === edited; // is something this target is built from newer than its output?
    for (const u of needs[v]) {
      g.inspect(u, v);
      inputs.push(outputs[u]);
      if (rebuilt[u]) {
        newer = true;
      }
    }
    const key = inputHash(sources[v], inputs);
    table.setText(v, KEY_IS, hex4(key));
    const stale = byTimestamp ? newer : key !== oldKeys[v];
    if (!stale) {
      table.setText(v, OUTPUT_IS, hex4(outputs[v]));
      g.markNode(v, 'done'); // a cache hit: the output of the last build is reused
      continue;
    }
    rebuilt[v] = true;
    outputs[v] = compileTarget(sources[v], inputs);
    table.setText(v, OUTPUT_IS, hex4(outputs[v]));
    if (outputs[v] === oldOutputs[v]) {
      table.mark(v, OUTPUT_IS, 'pivot');
      g.markNode(v, 'pivot'); // rebuilt, but nothing after it can tell
    } else {
      table.mark(v, OUTPUT_IS, 'frontier');
      g.markNode(v, 'frontier');
    }
  }
  return [rebuilt, outputs];
}

function sameList(a: number[], b: number[]): boolean {
  return a.length === b.length && a.every((x, i) => x === b[i]);
}

interface Input {
  graph: GraphSpec;
  sources: string[];
  costs: number[];
  edit: { target: number; source: string };
  rule: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Being checked');
  t.legend('done', 'Cache hit: not rebuilt');
  t.legend('frontier', 'Rebuilt');
  t.legend('pivot', 'Rebuilt, output unchanged');
  t.legend('target', 'Edited');
  const g = t.graph('targets', input.graph);
  const n = g.size();
  const names: string[] = [];
  for (let v = 0; v < n; v++) {
    names.push(g.label(v));
  }
  const needs: number[][] = names.map(() => []); // the targets each target depends on
  for (const { u, v } of g.edges()) {
    needs[v].push(u);
  }
  const sources = [...input.sources];
  const costs = input.costs;
  const order = buildOrder(n, needs);
  const [oldKeys, oldOutputs] = fullBuild(order, needs, sources);
  const table = t.table('hashes', names, ['inputs were', 'inputs are', 'output was', 'output is']);
  for (let v = 0; v < n; v++) {
    table.setText(v, KEY_WAS, hex4(oldKeys[v]));
    table.setText(v, OUTPUT_WAS, hex4(oldOutputs[v]));
  }
  const edit = input.edit;
  const edited = edit.target;
  sources[edited] = edit.source;
  table.mark(edited, KEY_WAS, 'target');
  t.note(`The source of ${names[edited]} is edited to: ${edit.source}`);
  const byTimestamp = input.rule === 'timestamp';
  const [rebuilt, outputs] = incrementalBuild(g, table, order, needs, sources, oldKeys, oldOutputs, edited, byTimestamp);
  let work = 0;
  let count = 0;
  for (let v = 0; v < n; v++) {
    if (rebuilt[v]) {
      work += costs[v];
      count += 1;
    }
  }
  const total = costs.reduce((a, b) => a + b, 0);
  t.set('targets rebuilt', `${count} of ${n}`);
  t.set('seconds of work', `${work} of ${total}`);
  if (byTimestamp && sameList(outputs, oldOutputs)) {
    t.note(`By timestamps ${count} of ${n} targets were rebuilt, and every output came out as it was`);
  } else if (count === n) {
    t.note(`Every target is built from ${names[edited]}, directly or through others, so all ${n} are rebuilt: `
      + 'nothing is saved');
  } else if (count === 1 && sameList(outputs, oldOutputs)) {
    t.note(`${names[edited]} was rebuilt and its output did not change, so the build stops there: `
      + `1 of ${n} targets, ${work} of ${total} seconds`);
  } else {
    t.note(`${count} of ${n} targets were rebuilt, ${work} of ${total} seconds; the rest were cache hits`);
  }
}
