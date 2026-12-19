// Syntax-tree diff: compare two versions of a program as trees, not as lines. First match what did
// not change: going down from the root of the old tree, a subtree that occurs unchanged in the new tree is
// matched whole, found by its hash. Then, going up from the leaves, match each remaining node with the
// node of the same kind that shares the largest part of its children. What the matching leaves over is
// the edit script: an unmatched node is an insert or a delete, a matched node with another name is an
// update, and a matched node in another place is a move.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

/** 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. */
function fnv1a(text: string): number {
  let h = 2166136261;
  for (const ch of text) {
    h = (h ^ ch.codePointAt(0)!) >>> 0;
    h = Math.imul(h, 16777619) >>> 0;
  }
  return h;
}

type NodeSpec = [number, string, string]; // parent, kind, name

/** A syntax tree. Each node has a kind (a call, a name, an assignment), a name that may be empty,
 * and children in order. The hash of a node covers its whole subtree. */
class Tree {
  parent: number[];
  kind: string[];
  name: string[];
  children: number[][];
  hash: number[];

  constructor(spec: NodeSpec[]) {
    this.parent = spec.map((node) => node[0]); // every parent comes before its children
    this.kind = spec.map((node) => node[1]);
    this.name = spec.map((node) => node[2]);
    this.children = spec.map(() => []);
    for (let k = 1; k < spec.length; k++) {
      this.children[this.parent[k]].push(k);
    }
    this.hash = new Array<number>(spec.length).fill(0);
    for (let k = spec.length - 1; k > -1; k--) {
      let text = this.kind[k] + ':' + this.name[k];
      for (const child of this.children[k]) {
        text += ',' + String(this.hash[child]);
      }
      this.hash[k] = fnv1a(text);
    }
  }

  size(): number {
    return this.parent.length;
  }

  label(k: number): string {
    return this.name[k] !== '' ? this.name[k] : this.kind[k];
  }
}

function draw(tree: Tree, nodes: TracedNodes): TracedNode[] {
  const picture: TracedNode[] = [];
  for (let k = 0; k < tree.size(); k++) {
    picture.push(nodes.create(k, tree.label(k)));
  }
  for (let k = 0; k < tree.size(); k++) {
    if (tree.children[k].length > 0) {
      picture[k].setChildren(tree.children[k].map((child) => picture[child]));
    }
  }
  return picture;
}

type Edit = [string, number, number]; // what, old node or -1, new node or -1

class Diff {
  old: Tree;
  new: Tree;
  oldPicture: TracedNode[];
  newPicture: TracedNode[];
  script: TracedGrid;
  toNew: number[]; // the new node each old node is matched with, or -1
  toOld: number[];
  edits: Edit[] = [];

  constructor(old: Tree, next: Tree, oldPicture: TracedNode[], newPicture: TracedNode[], script: TracedGrid) {
    this.old = old;
    this.new = next;
    this.oldPicture = oldPicture;
    this.newPicture = newPicture;
    this.script = script;
    this.toNew = new Array<number>(old.size()).fill(-1);
    this.toOld = new Array<number>(next.size()).fill(-1);
  }

  pair(a: number, b: number, state: string): void {
    this.toNew[a] = b;
    this.toOld[b] = a;
    this.oldPicture[a].mark(state);
    this.newPicture[b].mark(state);
  }

  /** Two identical subtrees: every node is matched with the node in the same place. */
  pairSubtrees(a: number, b: number): void {
    this.pair(a, b, 'done');
    for (let i = 0; i < this.old.children[a].length; i++) {
      this.pairSubtrees(this.old.children[a][i], this.new.children[b][i]);
    }
  }

  /** Is nothing in the subtree of new node b matched yet? */
  untouched(b: number): boolean {
    return this.toOld[b] < 0 && this.new.children[b].every((child) => this.untouched(child));
  }

  /** Match the subtree of old node a whole if the new tree holds the same subtree, and look
   * inside it if not. A single leaf says too little to be matched this way, unless it is the root. */
  topDown(a: number): void {
    if (this.old.children[a].length > 0 || this.old.parent[a] < 0) {
      for (let b = 0; b < this.new.size(); b++) {
        if (this.new.hash[b] === this.old.hash[a] && this.untouched(b)) {
          this.pairSubtrees(a, b);
          return;
        }
      }
    }
    for (const child of this.old.children[a]) {
      this.topDown(child);
    }
  }

  /** How many children of old node a have a counterpart among the children of new node b: the
   * child they are matched with, or an identical leaf that is still free. */
  common(a: number, b: number): number {
    const taken = new Array<boolean>(this.new.children[b].length).fill(false);
    let count = 0;
    for (const child of this.old.children[a]) {
      if (this.toNew[child] >= 0) {
        if (this.new.parent[this.toNew[child]] === b) {
          count += 1;
        }
        continue;
      }
      for (let j = 0; j < this.new.children[b].length; j++) {
        const other = this.new.children[b][j];
        if (!taken[j] && this.toOld[other] < 0 && this.new.hash[other] === this.old.hash[child]) {
          taken[j] = true;
          count += 1;
          break;
        }
      }
    }
    return count;
  }

  /** Nodes a and b are matched. Pair off their children that are still free: first the identical
   * ones, then those of the same kind, in order, and so on down. A pair that is not identical will
   * show up as an update. */
  adopt(a: number, b: number): void {
    for (const exact of [true, false]) {
      for (const child of this.old.children[a]) {
        if (this.toNew[child] >= 0) {
          continue;
        }
        for (const other of this.new.children[b]) {
          if (this.toOld[other] >= 0 || this.new.kind[other] !== this.old.kind[child]) {
            continue;
          }
          if (exact && this.new.hash[other] !== this.old.hash[child]) {
            continue;
          }
          this.pair(child, other, 'visited');
          this.adopt(child, other);
          break;
        }
      }
    }
  }

  /** After its children, match old node a with the free new node of the same kind that shares
   * the largest part of its children, if that is at least half. */
  bottomUp(a: number): void {
    for (const child of this.old.children[a]) {
      this.bottomUp(child);
    }
    if (this.toNew[a] >= 0 || this.old.children[a].length === 0) {
      return;
    }
    const mine = this.old.children[a].length;
    let best = -1;
    let bestCommon = 0;
    for (let b = 0; b < this.new.size(); b++) {
      if (this.toOld[b] >= 0 || this.new.kind[b] !== this.old.kind[a]) {
        continue;
      }
      const shared = this.common(a, b);
      const theirs = this.new.children[b].length;
      // the share is 2 * shared / (mine + theirs); compare two shares without dividing
      if (4 * shared >= mine + theirs && (
        best < 0 || shared * (mine + this.new.children[best].length) > bestCommon * (mine + theirs))) {
        best = b;
        bestCommon = shared;
      }
    }
    if (best >= 0) {
      this.pair(a, best, 'visited');
      this.adopt(a, best);
    }
  }

  /** Which children of new node b can stay where they are: of those that were children of old
   * node a, a longest run that is still in its old order. The others have to be moved. */
  stay(a: number, b: number): boolean[] {
    const kids = this.new.children[b];
    const was = new Array<number>(kids.length).fill(-1); // the place each child had among the children of a, or -1
    for (let j = 0; j < kids.length; j++) {
      const partner = this.toOld[kids[j]];
      if (a >= 0 && partner >= 0 && this.old.parent[partner] === a) {
        was[j] = this.old.children[a].indexOf(partner);
      }
    }
    const longest = new Array<number>(kids.length).fill(0); // the longest rising run that ends at child j
    const before = new Array<number>(kids.length).fill(-1);
    let end = -1;
    for (let j = 0; j < kids.length; j++) {
      if (was[j] < 0) {
        continue;
      }
      longest[j] = 1;
      for (let i = 0; i < j; i++) {
        if (was[i] >= 0 && was[i] < was[j] && longest[i] + 1 > longest[j]) {
          longest[j] = longest[i] + 1;
          before[j] = i;
        }
      }
      if (end < 0 || longest[j] > longest[end]) {
        end = j;
      }
    }
    const keep = new Array<boolean>(kids.length).fill(false);
    while (end >= 0) {
      keep[end] = true;
      end = before[end];
    }
    return keep;
  }

  edit(what: string, a: number, b: number, text: string, state: string): void {
    this.edits.push([what, a, b]);
    if (a >= 0) {
      this.oldPicture[a].mark(state);
    }
    if (b >= 0) {
      this.newPicture[b].mark(state);
    }
    const row = this.script.addRow(text);
    this.script.set(row, 0, this.edits.length);
  }

  /** Write the edits that produce new node b and everything below it. */
  describe(b: number, stays: boolean): void {
    const a = this.toOld[b];
    if (a < 0) {
      this.edit('insert', -1, b, 'insert ' + this.new.label(b), 'target');
    } else {
      if (this.old.name[a] !== this.new.name[b]) {
        this.edit('update', a, b, 'update ' + this.old.label(a) + ' to ' + this.new.label(b), 'path');
      }
      if (!stays) {
        this.edit('move', a, b, 'move ' + this.new.label(b), 'frontier');
      }
    }
    const keep = this.stay(a, b);
    for (let j = 0; j < this.new.children[b].length; j++) {
      this.describe(this.new.children[b][j], keep[j]);
    }
  }

  /** Delete what is left of the old tree: the nodes nothing was matched with, children first. */
  remove(a: number): void {
    for (const child of this.old.children[a]) {
      this.remove(child);
    }
    if (this.toNew[a] < 0) {
      this.edit('delete', a, -1, 'delete ' + this.old.label(a), 'target');
    }
  }

  run(): Edit[] {
    this.topDown(0);
    this.bottomUp(0);
    this.describe(0, this.toOld[0] === 0);
    this.remove(0);
    return this.edits;
  }
}

/** The length of a longest common subsequence of two lists of lines: what a line diff keeps. */
function commonLines(a: string[], b: string[]): number {
  const longest: number[][] = [];
  for (let i = 0; i < a.length + 1; i++) {
    longest.push(new Array<number>(b.length + 1).fill(0));
  }
  for (let i = a.length - 1; i > -1; i--) {
    for (let j = b.length - 1; j > -1; j--) {
      if (a[i] === b[j]) {
        longest[i][j] = longest[i + 1][j + 1] + 1;
      } else {
        longest[i][j] = Math.max(longest[i + 1][j], longest[i][j + 1]);
      }
    }
  }
  return longest[0][0];
}

interface Input {
  old: NodeSpec[];
  new: NodeSpec[];
  old_lines: string[];
  new_lines: string[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Matched: an identical subtree');
  t.legend('visited', 'Matched: same kind, enough children in common');
  t.legend('path', 'Update: same node, new name');
  t.legend('frontier', 'Move: same node, new place');
  t.legend('target', 'Inserted or deleted');
  const old = new Tree(input.old);
  const next = new Tree(input.new);
  const oldPicture = draw(old, t.nodes('old tree', 'tree'));
  const newPicture = draw(next, t.nodes('new tree', 'tree'));
  const script = t.table('edit script', [], ['step']);
  const edits = new Diff(old, next, oldPicture, newPicture, script).run();
  const kept = commonLines(input.old_lines, input.new_lines);
  const removed = input.old_lines.length - kept;
  const added = input.new_lines.length - kept;
  t.set('tree diff: edits', edits.length);
  t.set('line diff: lines removed', removed);
  t.set('line diff: lines added', added);
  if (edits.length === 0) {
    t.note('The trees are the same: nothing to do');
  } else if (edits.every(([what]) => what === 'insert' || what === 'delete') && edits.length === old.size() + next.size()) {
    t.note(`Nothing could be matched: the tree diff deletes all ${old.size()} old nodes and inserts all `
      + `${next.size()} new ones, and says no more than the line diff does`);
  } else {
    t.note(`The tree diff is ${edits.length} edit${edits.length !== 1 ? 's' : ''}. A line diff of the same `
      + `change removes ${removed} line${removed !== 1 ? 's' : ''} and adds ${added}`);
  }
}
