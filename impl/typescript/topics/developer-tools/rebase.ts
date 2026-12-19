// Rebasing: move a branch so that it starts from another commit. Find the merge base, the nearest
// commit both lines of history share, by walking back through parents. Then replay each commit of the
// branch on top of the new base, oldest first: the change a commit made to its parent is applied to the new
// tip as a three-way merge, and the result is a new commit with a new parent and so a new id. A commit
// whose change is already there is dropped, and a conflict stops the replay. Merging the same two tips
// instead makes one commit with two parents and rewrites nothing. Every letter stands for one line.
import { Tracer, type GraphSpec, type TracedGraph, type TracedText } from '#algoviz';

/** 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. */
function fnv1a(text: string): number {
  let h = 2166136261;
  for (const ch of text) {
    h = (h ^ ch.codePointAt(0)!) >>> 0;
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h;
}

/** A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal digits. */
function hex4(h: number): string {
  const folded = (h >>> 16) ^ (h % 65536);
  const digits = '0123456789abcdef';
  let out = '';
  for (let shift = 12; shift > -4; shift -= 4) {
    out += digits[(folded >> shift) % 16];
  }
  return out;
}

/** Commits, each with one parent (-1 for the first), the file as it is at that commit, and an id
 * that is the hash of the parent's id, the file and the message. A merge commit has a second parent. */
class History {
  names: string[] = [];
  parent: number[] = [];
  other: number[] = []; // the second parent of a merge commit, or -1
  files: string[] = [];
  ids: string[] = [];
  picture: TracedGraph | null = null;

  add(name: string, parent: number, file: string, message: string, other: number = -1): number {
    let above = parent >= 0 ? this.ids[parent] : '';
    if (other >= 0) {
      above += '+' + this.ids[other];
    }
    this.names.push(name);
    this.parent.push(parent);
    this.other.push(other);
    this.files.push(file);
    this.ids.push(hex4(fnv1a(above + '|' + file + '|' + message)));
    return this.names.length - 1;
  }

  mark(commit: number, state: string): void {
    if (this.picture !== null) {
      this.picture.markNode(commit, state);
    }
  }
}

/** Line `side` up with `base` along a longest common subsequence. Return, for each line of the
 * base, the line of `side` it is matched with, or -1 if the side changed or deleted it. */
function align(base: string, side: string): number[] {
  const n = base.length;
  const m = side.length;
  // longest[i][j]: the most lines base[i:] and side[j:] share
  const longest: number[][] = [];
  for (let i = 0; i < n + 1; i++) {
    longest.push(new Array<number>(m + 1).fill(0));
  }
  for (let i = n - 1; i > -1; i--) {
    for (let j = m - 1; j > -1; j--) {
      if (base[i] === side[j]) {
        longest[i][j] = longest[i + 1][j + 1] + 1;
      } else {
        longest[i][j] = Math.max(longest[i + 1][j], longest[i][j + 1]);
      }
    }
  }
  const match = new Array<number>(n).fill(-1);
  let i = 0;
  let j = 0;
  while (i < n && j < m) {
    if (base[i] === side[j]) {
      match[i] = j;
      i += 1;
      j += 1;
    } else if (longest[i + 1][j] >= longest[i][j + 1]) {
      i += 1;
    } else {
      j += 1;
    }
  }
  return match;
}

/** A run of lines as it is named in a caption. */
function show(lines: string): string {
  return lines !== '' ? lines : 'nothing';
}

/** Apply to `tip` the change that turns `before` into `after`: a three-way merge whose base is
 * `before`. Return how many regions of the tip were changed, or -1 at a conflict. */
function replay(before: TracedText, after: TracedText, tip: TracedText, t: Tracer): number {
  const base = before.toString();
  const theirs = after.toString();
  const ours = tip.toString();
  const inOurs = align(base, ours);
  const inTheirs = align(base, theirs);
  const n = base.length;
  let b = 0; // how far the walk has come in the base, in the tip and in the commit
  let o = 0;
  let th = 0;
  let shift = 0; // how much longer the tip has grown through the regions already applied
  let applied = 0;
  while (b < n || o < ours.length || th < theirs.length) {
    let end = b;
    while (end < n && (inOurs[end] < 0 || inTheirs[end] < 0)) {
      end += 1;
    }
    const ourEnd = end < n ? inOurs[end] : ours.length;
    const theirEnd = end < n ? inTheirs[end] : theirs.length;
    if (end === b && ourEnd === o && theirEnd === th) { // a line all three have: step over it
      b += 1;
      o += 1;
      th += 1;
      continue;
    }
    const was = base.slice(b, end);
    const mine = ours.slice(o, ourEnd);
    const changed = theirs.slice(th, theirEnd);
    if (changed !== was) { // the commit changed this region
      for (let k = th; k < theirEnd; k++) {
        after.mark(k, 'frontier');
      }
      if (mine === was) {
        tip.splice(o + shift, ourEnd - o, changed);
        for (let k = 0; k < changed.length; k++) {
          tip.mark(o + shift + k, 'done');
        }
        shift += changed.length - (ourEnd - o);
        applied += 1;
      } else if (mine !== changed) {
        for (let k = o + shift; k < ourEnd + shift; k++) {
          tip.mark(k, 'target');
        }
        t.note(`Conflict: the commit turns ${show(was)} into ${show(changed)}, but the new base has `
          + `${show(mine)} there`);
        return -1;
      }
    }
    b = end;
    o = ourEnd;
    th = theirEnd;
  }
  return applied;
}

/** The nearest commit that both `a` and `b` descend from: mark every ancestor of `a`, then walk
 * back from `b` to the first marked commit. */
function mergeBase(h: History, a: number, b: number): number {
  const seen = new Array<boolean>(h.names.length).fill(false);
  let c = a;
  while (c >= 0) {
    seen[c] = true;
    h.mark(c, 'visited');
    c = h.parent[c];
  }
  c = b;
  while (c >= 0 && !seen[c]) {
    h.mark(c, 'frontier');
    c = h.parent[c];
  }
  if (c >= 0) {
    h.mark(c, 'pivot');
  }
  return c;
}

/** Show another version of the file on a strip. */
function load(strip: TracedText, file: string): void {
  strip.splice(0, strip.size(), file);
}

/** Replay the commits that `branch` has and `onto` has not on top of `onto`. Return the new tip
 * of the branch, or -1 if the replay stopped at a conflict. */
function rebase(h: History, branch: number, onto: number, before: TracedText, after: TracedText, tip: TracedText,
  t: Tracer): number {
  const base = mergeBase(h, onto, branch);
  t.set('merge base', base >= 0 ? h.names[base] : 'none');
  if (base === onto) {
    t.note(`${h.names[branch]} already starts from ${h.names[onto]}: there is nothing to replay`);
    return branch;
  }
  const todo: number[] = []; // the commits to replay, oldest first
  let c = branch;
  while (c !== base) {
    todo.unshift(c);
    c = h.parent[c];
  }
  let at = onto;
  for (const commit of todo) {
    h.mark(commit, 'active');
    t.set('replaying', h.names[commit]);
    load(before, h.parent[commit] >= 0 ? h.files[h.parent[commit]] : '');
    load(after, h.files[commit]);
    const applied = replay(before, after, tip, t);
    if (applied < 0) {
      h.mark(commit, 'target');
      return -1;
    }
    if (applied === 0) {
      h.mark(commit, 'tree');
      t.note(`The change of ${h.names[commit]} is already in the new base: it is dropped`);
      continue;
    }
    at = h.add(h.names[commit] + "'", at, tip.toString(), h.names[commit]);
    h.mark(at, 'done');
    h.mark(commit, 'path');
    t.note(`${h.names[at]} makes the change of ${h.names[commit]} on a new parent, so it is a new commit: `
      + `id ${h.ids[at]}, where ${h.names[commit]} is ${h.ids[commit]}`);
  }
  return at;
}

/** Merge `branch` into `onto`: one three-way merge of the two tips with the merge base as the
 * base. Return the merge commit, or -1 at a conflict. */
function merge(h: History, branch: number, onto: number, before: TracedText, after: TracedText, tip: TracedText,
  t: Tracer): number {
  const base = mergeBase(h, onto, branch);
  t.set('merge base', base >= 0 ? h.names[base] : 'none');
  if (base === onto || base === branch) {
    t.note('One tip is an ancestor of the other: there is nothing to merge');
    return base === onto ? branch : onto;
  }
  load(before, base >= 0 ? h.files[base] : '');
  load(after, h.files[branch]);
  if (replay(before, after, tip, t) < 0) {
    h.mark(branch, 'target');
    return -1;
  }
  const made = h.add('m', onto, tip.toString(), 'merge', branch);
  h.mark(made, 'done');
  return made;
}

/** The history as a picture: the line that leads to `onto`, and anything made by the run, in one
 * row, and the other commits in a row below; a commit sits one column to the right of its parent. */
function drawing(h: History, onto: number, firstNew: number): GraphSpec {
  const count = h.names.length;
  const upper: boolean[] = [];
  for (let k = 0; k < count; k++) {
    upper.push(k >= firstNew);
  }
  let c = onto;
  while (c >= 0) {
    upper[c] = true;
    c = h.parent[c];
  }
  const column = new Array<number>(count).fill(0);
  let columns = 1;
  for (let k = 0; k < count; k++) {
    if (h.parent[k] >= 0) {
      column[k] = column[h.parent[k]] + 1;
    }
    columns = Math.max(columns, column[k] + 1);
  }
  const nodes: GraphSpec['nodes'] = [];
  const edges: number[][] = [];
  for (let k = 0; k < count; k++) {
    nodes.push({ label: h.names[k], x: (2 * column[k] + 1) / (2 * columns), y: upper[k] ? 0.25 : 0.8 });
    if (h.parent[k] >= 0) {
      edges.push([k, h.parent[k]]);
    }
    if (h.other[k] >= 0) {
      edges.push([k, h.other[k]]);
    }
  }
  return { directed: true, nodes, edges };
}

interface Input {
  commits: { name: string; parent: string; file: string }[];
  branch: string;
  onto: string;
  mode: string;
}

function read(input: Input): History {
  const h = new History();
  for (const commit of input.commits) {
    const parent = commit.parent !== '' ? h.names.indexOf(commit.parent) : -1;
    h.add(commit.name, parent, commit.file, commit.name);
  }
  return h;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Not made yet');
  t.legend('visited', 'Ancestor of the new base');
  t.legend('frontier', 'On the branch only');
  t.legend('pivot', 'Merge base');
  t.legend('active', 'Being replayed');
  t.legend('done', 'New commit, and the lines it changed');
  t.legend('path', 'Replayed: the old commit is left behind');
  t.legend('tree', 'Dropped: already in the new base');
  t.legend('target', 'Conflict');
  const merging = input.mode === 'merge';
  const h = read(input);
  const originals = h.names.length;
  const branch = h.names.indexOf(input.branch);
  const onto = h.names.indexOf(input.onto);
  // A first run, not shown, finds out which commits will be made, so that the picture has a place for each.
  const plan = read(input);
  const quiet = Tracer.none();
  const planParent = quiet.text('parent', '');
  const planCommit = quiet.text('commit', '');
  const planTip = quiet.text('tip', plan.files[onto]);
  if (merging) {
    merge(plan, branch, onto, planParent, planCommit, planTip, quiet);
  } else {
    rebase(plan, branch, onto, planParent, planCommit, planTip, quiet);
  }
  h.picture = t.graph('history', drawing(plan, onto, originals));
  for (let k = originals; k < plan.names.length; k++) {
    h.mark(k, 'rejected');
  }
  const before = t.text('parent', '');
  const after = t.text('commit', '');
  const tip = t.text('new tip', h.files[onto]);
  if (merging) {
    const made = merge(h, branch, onto, before, after, tip, t);
    if (made < 0) {
      t.note('The merge stops with a conflict left to resolve by hand');
    } else if (made >= originals) {
      t.note(`One new commit, m, has two parents, ${h.names[onto]} and ${h.names[branch]}. Nothing was `
        + 'rewritten: every old commit is still in the history, and the history is no longer a line');
    }
    return;
  }
  const made = rebase(h, branch, onto, before, after, tip, t);
  const replayed = h.names.length - originals;
  if (made < 0) {
    t.note(`The replay stops after ${replayed} new commit${replayed !== 1 ? 's' : ''}. Someone has to `
      + `resolve the conflict and continue, or give up and go back to ${h.names[branch]}`);
  } else if (made >= originals) {
    t.note(`The branch now ends at ${h.names[made]}, in one line after ${h.names[onto]}, as if the work had `
      + 'started there. The commits are new ones; the old ones are left behind with no branch on them');
  } else if (made === onto) {
    t.note(`Every change of the branch is already in ${h.names[onto]}: the branch now ends there`);
  }
}
