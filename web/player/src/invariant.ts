// What stays true while an algorithm runs: its invariants, checked against the picture at every step.
//
// A lecturer states an invariant at the whiteboard ("everything left of here is sorted") and asks the
// class to believe it. Here each one is a rule that is worked out from the state on the stage, so the
// player can show where it holds, and say so the moment code a reader has edited breaks it.
//
// The rules of a topic are data (`catalog/invariants.json`). A test holds every rule against every
// recording of its topic: a rule that fails at any step it applies to does not ship.

import type { ArrayState, GraphState, NodesState, State } from './model';
import { formatNumber } from './plane';
import type { TraceEvent } from './trace';

/** One rule, as the catalog writes it. */
export interface Rule {
  /** The statement, in a sentence. */
  says: string;
  /** What is checked. */
  check: 'sorted' | 'final' | 'compare' | 'heap' | 'contains' | 'settled' | 'search-tree';
  /** The id of the structure it is about. */
  on: string;
  /** Array rules: the first and last position it covers (see `resolve`), or `where` in their place. */
  from?: string;
  to?: string;
  /** Array rules: the positions carrying this mark, in place of `from` and `to`. */
  where?: string;
  /** `sorted`, `heap`: largest first. */
  descending?: boolean;
  /** `compare`: how every covered value stands to `than`. */
  rel?: '<' | '<=' | '>' | '>=';
  /** `compare`: a position (written `@pivot` or `@lo + 1`) whose value is meant, or a variable, or a number. */
  than?: string;
  /** `contains`: the variable holding what is searched for. */
  what?: string;
  /** `settled`: the mark of a node whose value is not to change again. */
  state?: string;
  /** A word or two for the bracket drawn under an array. */
  name?: string;
  /** Array rules: another array whose pointers and ranges `from` and `to` are read from. */
  ranges?: string;
  /**
   * A loop invariant is true each time round the loop, not at every instant inside it. This names
   * the range or pointer (of the array the positions are read from) that the code sets at the top of
   * its loop: the rule must hold at those steps, and between them it may be out of true for a moment.
   */
  checked?: string;
}

/** A stretch of an array that a rule covers at one step. */
export interface Span {
  id: string;
  lo: number;
  hi: number;
  name: string;
}

export interface Finding {
  rule: Rule;
  /** False while the rule has nothing to say: its pointers are not on the stage yet. */
  applies: boolean;
  holds: boolean;
  /** How many elements, nodes or keys it covers at this step. */
  covers: number;
  spans: Span[];
  /** Why it does not hold, in words, when it does not. */
  broken: string;
  /** Inside a loop whose invariant is promised only at the top: not holding now is no fault. */
  between: boolean;
}

const QUIET = (rule: Rule): Finding => ({ rule, applies: false, holds: true, covers: 0, spans: [], broken: '', between: false });

/**
 * A position or a number written in the catalog: an integer, `size` (the length), `last`, a pointer's
 * name, a range's end (`prefix.hi`), or a variable holding a number, each optionally plus or minus an
 * integer. Null when the name is not on the stage at this step.
 */
export function resolve(text: string, a: ArrayState | null, state: State): number | null {
  const match = /^\s*(.+?)\s*(?:([+-])\s*(\d+))?\s*$/.exec(text);
  if (!match) return null;
  const [, name, sign, amount] = match;
  const shift = amount ? (sign === '-' ? -1 : 1) * Number(amount) : 0;
  let base: number | null = null;
  if (/^-?\d+$/.test(name)) base = Number(name);
  else if (a && name === 'size') base = a.size;
  else if (a && name === 'last') base = a.size - 1;
  else if (a && name === 'heap') base = a.heap;
  else {
    const range = /^(.+)\.(lo|hi)$/.exec(name);
    if (a && range && a.ranges[range[1]]) base = a.ranges[range[1]][range[2] as 'lo' | 'hi'];
    else if (a && name in a.pointers) base = a.pointers[name];
    else {
      const variable = state.vars.find((v) => v.name === name);
      if (variable && typeof variable.value === 'number') base = variable.value;
    }
  }
  return base === null ? null : base + shift;
}

function place(a: ArrayState, index: number): string {
  return `${a.id}[${index}] = ${formatNumber(a.items[index].value)}`;
}

/** The positions an array rule covers at this step, or null when it does not apply. */
function covered(rule: Rule, a: ArrayState, state: State): number[] | null {
  const named = rule.ranges ? state.structures[rule.ranges] : a;
  if (named?.kind !== 'array') return null;
  if (rule.where) {
    const marked: number[] = [];
    for (let k = 0; k < a.size; k++) if (a.marks[k] === rule.where) marked.push(k);
    return marked;
  }
  const lo = resolve(rule.from ?? '0', named, state);
  const hi = resolve(rule.to ?? 'last', named, state);
  if (lo === null || hi === null) return null;
  const positions: number[] = [];
  for (let k = Math.max(0, lo); k <= Math.min(a.size - 1, hi); k++) positions.push(k);
  return positions;
}

/** Runs of neighbouring positions, each a bracket under the array. */
function spans(rule: Rule, a: ArrayState, positions: number[]): Span[] {
  const found: Span[] = [];
  for (const k of positions) {
    const last = found[found.length - 1];
    if (last && last.hi === k - 1) last.hi = k;
    else found.push({ id: a.id, lo: k, hi: k, name: rule.name ?? rule.check });
  }
  return found;
}

function array(rule: Rule, a: ArrayState, state: State, end: State): Finding {
  const positions = covered(rule, a, state);
  if (positions === null) return QUIET(rule);
  const value = (k: number) => a.items[k].value;
  let broken = '';
  switch (rule.check) {
    case 'sorted':
      for (let n = 1; n < positions.length && !broken; n++) {
        const [left, right] = [positions[n - 1], positions[n]];
        if (rule.descending ? value(left) < value(right) : value(left) > value(right)) {
          broken = `${place(a, left)} is ${rule.descending ? 'smaller' : 'larger'} than ${place(a, right)}`;
        }
      }
      break;
    case 'final': {
      const last = end.structures[a.id];
      if (last?.kind !== 'array') return QUIET(rule);
      for (const k of positions) {
        if (last.items[k]?.value !== value(k)) {
          broken = `${place(a, k)}, but the run ends with ${formatNumber(last.items[k]?.value ?? NaN)} there`;
          break;
        }
      }
      break;
    }
    case 'compare': {
      const than = rule.than ?? '';
      let bound: number | null;
      let named: string;
      if (than.startsWith('@')) {
        const at = resolve(than.slice(1), a, state);
        if (at === null || at < 0 || at >= a.size) return QUIET(rule);
        bound = value(at);
        named = place(a, at);
      } else {
        bound = resolve(than, a, state);
        named = bound === null ? '' : `${than} = ${formatNumber(bound)}`;
      }
      if (bound === null) return QUIET(rule);
      const ok: Record<string, (v: number, b: number) => boolean> = {
        '<': (v, b) => v < b, '<=': (v, b) => v <= b, '>': (v, b) => v > b, '>=': (v, b) => v >= b,
      };
      const test = ok[rule.rel ?? '<='];
      const bad = positions.find((k) => !test(value(k), bound));
      if (bad !== undefined) broken = `${place(a, bad)} is not ${rule.rel ?? '<='} ${named}`;
      break;
    }
    case 'heap': {
      // Element n of the covered stretch sits over elements 2n + 1 and 2n + 2 of it.
      for (let n = 1; n < positions.length && !broken; n++) {
        const [parent, child] = [positions[(n - 1) >> 1], positions[n]];
        if (rule.descending ? value(parent) > value(child) : value(parent) < value(child)) {
          broken = `${place(a, child)} is ${rule.descending ? 'smaller' : 'larger'} than its parent ${place(a, parent)}`;
        }
      }
      break;
    }
    case 'contains': {
      const target = resolve(rule.what ?? 'target', a, state);
      if (target === null) return QUIET(rule);
      const inside = new Set(positions);
      for (let k = 0; k < a.size; k++) {
        if (value(k) === target && !inside.has(k) && !positions.some((p) => value(p) === target)) {
          broken = `${formatNumber(target)} is at position ${k}, outside what is still being searched`;
          break;
        }
      }
      break;
    }
    default:
      return QUIET(rule);
  }
  return { rule, applies: true, holds: broken === '', covers: positions.length, spans: spans(rule, a, positions), broken, between: false };
}

function settled(rule: Rule, g: GraphState, end: State): Finding {
  const last = end.structures[g.id];
  if (last?.kind !== 'graph') return QUIET(rule);
  let covers = 0;
  let broken = '';
  g.nodes.forEach((node, k) => {
    if (node.state !== (rule.state ?? 'done')) return;
    covers++;
    const final = last.nodes[k]?.value ?? null;
    if (!broken && node.value !== final) {
      broken = `${node.label} is marked with ${node.value === null ? 'no value' : formatNumber(node.value)}, but ends with ${final === null ? 'none' : formatNumber(final)}`;
    }
  });
  return { rule, applies: true, holds: broken === '', covers, spans: [], broken, between: false };
}

/**
 * A search tree: every key under a node's `left` is smaller than the node's, every key under its
 * `right` is not smaller (equal keys go right in the catalog's trees). Nodes not hanging from any
 * other are each the root of a tree of their own, which covers a node made but not yet linked in.
 */
function searchTree(rule: Rule, s: NodesState): Finding {
  const byId = new Map(s.nodes.map((node) => [node.id, node]));
  const children = new Set<number>();
  for (const node of s.nodes) for (const field of ['left', 'right']) if (node.links[field] !== undefined) children.add(node.links[field]);
  let covers = 0;
  let broken = '';
  const walk = (id: number | undefined, low: number, high: number, seen: Set<number>): void => {
    const node = id === undefined ? undefined : byId.get(id);
    if (!node || broken || seen.has(node.id)) return;
    seen.add(node.id);
    covers++;
    if (node.value < low || node.value > high) {
      broken = `${formatNumber(node.value)} is on the wrong side of an ancestor`;
      return;
    }
    // A key equal to its ancestor's may sit on either side: the trees of the catalog differ on that.
    walk(node.links.left, low, node.value, seen);
    walk(node.links.right, node.value, high, seen);
  };
  for (const node of s.nodes) if (!children.has(node.id)) walk(node.id, -Infinity, Infinity, new Set());
  return { rule, applies: s.nodes.length > 0, holds: broken === '', covers, spans: [], broken, between: false };
}

/** Whether a step is the top of the loop a rule is promised at: the event that set the range or pointer it names. */
export function checkpoint(rule: Rule, event: TraceEvent | null): boolean {
  if (!rule.checked) return true;
  return !!event && (event.op === 'array.range' || event.op === 'array.pointer') && event.name === rule.checked && event.id === (rule.ranges ?? rule.on);
}

/**
 * Where every rule of a topic stands at one step. `end` is the state the run finishes in, and
 * `event` the step just taken (null before the first).
 */
export function inspect(rules: readonly Rule[], state: State, end: State, event: TraceEvent | null = null): Finding[] {
  return rules.map((rule) => {
    const structure = state.structures[rule.on];
    if (!structure) return QUIET(rule);
    if (structure.kind === 'array') {
      const found = array(rule, structure, state, end);
      return { ...found, between: found.applies && !checkpoint(rule, event) };
    }
    if (structure.kind === 'graph' && rule.check === 'settled') return settled(rule, structure, end);
    if (structure.kind === 'nodes' && rule.check === 'search-tree') return searchTree(rule, structure);
    return QUIET(rule);
  });
}

/** How a finding is shown: holding, part way round a loop that restores it, or broken. */
export function tone(finding: Finding): 'holds' | 'between' | 'broken' {
  return finding.holds ? 'holds' : finding.between ? 'between' : 'broken';
}
