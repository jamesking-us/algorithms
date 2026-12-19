// Traces and spans: a trace arrives as a flat list of span records, each naming its parent. Link the
// records into a tree, then walk it bottom-up: a span's time is its end minus its start, its self time is
// what is left once the stretches covered by its children are taken out, and its tokens add up over its
// subtree. The slowest path follows the longest child down from the root.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

const START = 0; // the columns of the table
const END = 1;
const TIME = 2;
const SELF = 3;
const TOKENS = 4;
const ALL_TOKENS = 5;

interface SpanRecord {
  id: number;
  parent: number;
  name: string;
  start: number;
  end: number;
  tokens: number;
}

class Span {
  readonly id: number;
  readonly parentId: number; // 0 for a root
  readonly name: string;
  readonly start: number;
  readonly end: number;
  readonly tokens: number;
  readonly row: number; // its row of the table
  readonly view: TracedNode; // its node on screen
  readonly children: Span[] = [];
  orphan = false; // true if its parent is not in the trace
  time = 0;
  selfTime = 0;
  allTokens = 0;

  constructor(record: SpanRecord, row: number, view: TracedNode) {
    this.id = record.id;
    this.parentId = record.parent;
    this.name = record.name;
    this.start = record.start;
    this.end = record.end;
    this.tokens = record.tokens;
    this.row = row;
    this.view = view;
  }
}

/** Make a span of each record and hang it under its parent. Return the roots, in input order: the
 * spans with no parent, and the orphans whose parent is not in the trace. */
function assemble(records: SpanRecord[], nodes: TracedNodes, table: TracedGrid, t: Tracer): Span[] {
  const spans: Span[] = [];
  const byId = new Map<number, Span>();
  for (let row = 0; row < records.length; row++) {
    const record = records[row];
    const span = new Span(record, row, nodes.create(record.id, record.name));
    table.set(row, START, span.start);
    table.set(row, END, span.end);
    table.set(row, TOKENS, span.tokens);
    spans.push(span);
    byId.set(span.id, span);
  }
  const roots: Span[] = [];
  for (const span of spans) {
    const parent = byId.get(span.parentId);
    if (span.parentId === 0) {
      roots.push(span);
    } else if (parent !== undefined) {
      parent.children.push(span);
    } else {
      span.orphan = true;
      span.view.mark('rejected');
      t.note(
        `Span ${span.id} (${span.name}) names parent ${span.parentId}, which is not in the trace: ` +
          'it is an orphan, kept as a root of its own',
      );
      roots.push(span);
    }
  }
  for (const span of spans) {
    if (span.children.length > 0) {
      byStart(span.children);
      span.view.setChildren(span.children.map((child) => child.view));
    }
  }
  return roots;
}

/** Insertion sort by start time; spans that start together stay in input order. */
function byStart(children: Span[]): void {
  for (let i = 1; i < children.length; i++) {
    const span = children[i];
    let j = i;
    while (j > 0 && children[j - 1].start > span.start) {
      children[j] = children[j - 1];
      j -= 1;
    }
    children[j] = span;
  }
}

/** Post-order: finish the children, then fill in this span's time, self time and subtree tokens. */
function measure(span: Span, table: TracedGrid): void {
  span.view.mark('active');
  span.allTokens = span.tokens;
  let covered = 0; // how much of this span its children cover; they may overlap each other
  let reached = span.start; // the children cover everything up to here, as far as they have been counted
  for (const child of span.children) {
    measure(child, table);
    span.allTokens += child.allTokens;
    const begin = Math.max(child.start, reached);
    const finish = Math.min(child.end, span.end);
    if (finish > begin) {
      covered += finish - begin;
      reached = finish;
    }
  }
  span.time = span.end - span.start;
  span.selfTime = span.time - covered;
  table.set(span.row, TIME, span.time);
  table.set(span.row, SELF, span.selfTime);
  table.set(span.row, ALL_TOKENS, span.allTokens);
  span.view.note(`${span.time} ms`);
  span.view.mark(span.orphan ? 'rejected' : 'visited');
}

/** From the root, step into the longest child, until a span spends more time in itself than in any
 * one child. Return the spans on the path. */
function slowestPath(root: Span, table: TracedGrid): Span[] {
  const path: Span[] = [];
  let span = root;
  while (true) {
    path.push(span);
    span.view.mark('path');
    let longest: Span | null = null;
    for (const child of span.children) {
      if (longest === null || child.time > longest.time) {
        longest = child;
      }
    }
    if (longest === null || longest.time < span.selfTime) {
      table.mark(span.row, SELF, 'path');
      return path;
    }
    span = longest;
  }
}

interface Input {
  spans: SpanRecord[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Orphan');
  t.legend('path', 'Slowest path');
  const records = input.spans;
  const nodes = t.nodes('trace', 'tree');
  const table = t.table(
    'spans',
    records.map((r) => `${r.id} ${r.name}`),
    ['start', 'end', 'time', 'self time', 'tokens', 'all tokens'],
  );
  const roots = assemble(records, nodes, table, t);
  if (roots.length === 0) {
    t.note('No span is a root: the parent links run in a circle');
    return;
  }
  for (const root of roots) {
    measure(root, table);
  }
  const main = roots[0];
  const path = slowestPath(main, table);
  const last = path[path.length - 1];
  t.note(
    `The run took ${main.time} ms and ${main.allTokens} tokens. The slowest path ends at span ${last.id} ` +
      `(${last.name}), with ${last.selfTime} ms of its own`,
  );
}
