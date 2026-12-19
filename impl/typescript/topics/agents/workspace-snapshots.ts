// Snapshots and rewind: an agent's workspace of files is kept as a tree whose nodes are never changed
// once made. Writing a file makes a new leaf and new copies of the directories on the path up to the
// root, and everything else is shared with the tree before. A snapshot is then just a pointer to a root:
// taking one before each step costs nothing, rewinding is moving a pointer back, and two attempts can
// branch from the same snapshot. What a step does outside the workspace, such as sending a message, is
// not in the tree and no rewind brings it back. The steps are scripted; no agent runs here.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

const FILES = 0; // the columns of the cost table
const COPIED = 1;
const FULL = 2;

interface EntrySpec {
  name: string;
  children?: EntrySpec[];
}

/** A file or a directory in one or more versions of the workspace. Never changed once the step
 * that made it is over. */
class Entry {
  name: string;
  version: number; // of a file's content; 0 for a directory
  children: Entry[] | null; // null for a file
  madeIn: number; // the step that made this entry
  node: TracedNode; // its picture

  constructor(name: string, version: number, children: Entry[] | null, madeIn: number, node: TracedNode) {
    this.name = name;
    this.version = version;
    this.children = children;
    this.madeIn = madeIn;
    this.node = node;
  }
}

class Workspace {
  t: Tracer;
  nodes: TracedNodes;
  all: Entry[] = []; // every entry that still exists, in the order made
  step = 0;
  fresh: Entry[] = []; // the entries the last step made
  current: Entry;
  snapshots: Entry[];

  constructor(t: Tracer, spec: EntrySpec) {
    this.t = t;
    this.nodes = t.nodes('workspace', 'tree');
    this.current = this.build(spec);
    this.snapshots = [];
    this.nodes.pointer('head', this.current.node);
  }

  private make(name: string, version: number, children: Entry[] | null): Entry {
    const entry = new Entry(name, version, children, this.step, this.nodes.create(version, name));
    if (children !== null) {
      entry.node.setChildren(children.map((child) => child.node));
    }
    this.all.push(entry);
    return entry;
  }

  private build(spec: EntrySpec): Entry {
    if (spec.children === undefined) {
      return this.make(spec.name, 1, null);
    }
    return this.make(spec.name, 0, spec.children.map((child) => this.build(child)));
  }

  /** The number of entries in the tree under `entry`: what a full copy would have to make. */
  count(entry: Entry): number {
    if (entry.children === null) {
      return 1;
    }
    let total = 1;
    for (const child of entry.children) {
      total += this.count(child);
    }
    return total;
  }

  /** Remember the current tree. Nothing is copied: a snapshot is its root. Returns its number;
   * if nothing has changed since the last snapshot, that one is returned. */
  snapshot(): number {
    for (let k = 0; k < this.snapshots.length; k++) {
      if (this.snapshots[k] === this.current) {
        return k;
      }
    }
    this.snapshots.push(this.current);
    this.current.node.note(`s${this.snapshots.length - 1}`);
    return this.snapshots.length - 1;
  }

  beginStep(): void {
    for (const entry of this.fresh) {
      entry.node.mark('idle');
    }
    this.fresh = [];
    this.step += 1;
  }

  /** Give the file at `path` new content, in a new version of the tree. */
  write(path: string[]): void {
    const root = this.writeAt(this.current, path, 0);
    if (root !== this.current) {
      this.current = root;
      this.nodes.pointer('head', root.node);
    }
  }

  /** A version of `entry` in which the file at path[depth:] is new. Entries this step has already
   * made are its own to change; anything older is copied, sharing all its other children. */
  private writeAt(entry: Entry, path: string[], depth: number): Entry {
    if (depth === path.length) {
      const leaf = this.make(entry.name, entry.version + 1, null);
      leaf.node.note(`v${leaf.version}`);
      this.markFresh(leaf);
      return leaf;
    }
    const entryChildren = entry.children!;
    let k = 0;
    while (entryChildren[k].name !== path[depth]) {
      k += 1;
    }
    const changed = this.writeAt(entryChildren[k], path, depth + 1);
    if (entry.madeIn === this.step) {
      if (changed !== entryChildren[k]) {
        entryChildren[k] = changed;
        entry.node.setChildren(entryChildren.map((child) => child.node));
      }
      return entry;
    }
    const children = [...entryChildren];
    children[k] = changed;
    const copy = this.make(entry.name, 0, children);
    this.markFresh(copy);
    return copy;
  }

  private markFresh(entry: Entry): void {
    entry.node.mark('frontier');
    this.fresh.push(entry);
  }

  /** Go back to a snapshot: move the pointer. Entries that no snapshot and no current tree
   * reaches any more are released. Returns how many were. */
  rewind(snapshot: number): number {
    this.current = this.snapshots[snapshot];
    this.nodes.pointer('head', this.current.node);
    const reached: Entry[] = [];
    for (const root of this.snapshots) {
      this.reach(root, reached);
    }
    const kept: Entry[] = [];
    let released = 0;
    for (const entry of this.all) {
      if (reached.includes(entry)) {
        kept.push(entry);
      } else {
        this.nodes.free(entry.node);
        released += 1;
      }
    }
    this.all = kept;
    this.fresh = this.fresh.filter((entry) => kept.includes(entry));
    return released;
  }

  private reach(entry: Entry, reached: Entry[]): void {
    if (reached.includes(entry)) {
      return;
    }
    reached.push(entry);
    if (entry.children !== null) {
      for (const child of entry.children) {
        this.reach(child, reached);
      }
    }
  }

  /** Every file under `entry` with the version of its content, untraced. */
  files(entry: Entry, path: string, found: [string, number][]): void {
    if (entry.children === null) {
      found.push([path, entry.version]);
      return;
    }
    for (const child of entry.children) {
      this.files(child, path === '' ? child.name : `${path}/${child.name}`, found);
    }
  }
}

interface Step {
  do: string;
  what?: string;
  paths?: string[];
  text?: string;
  to?: number;
  keep?: boolean;
}

/** Carry out the scripted steps. Return the entries copied in all and what full copies would have
 * cost. */
function runSteps(workspace: Workspace, steps: Step[], cost: TracedGrid, outbox: TracedGrid | null,
  t: Tracer): [number, number] {
  let copiedTotal = 0;
  let fullTotal = 0;
  const sentRows: number[] = []; // rows of the outbox
  const sentAfter: number[] = []; // the snapshot each message was sent after
  let shown = 0; // the number of snapshots last shown
  for (const step of steps) {
    const kind = step.do;
    if (kind === 'rewind') {
      const to = step.to!;
      if (step.keep!) {
        const kept = workspace.snapshot();
        t.note(`Keep this attempt as snapshot s${kept}, then go back to s${to} to try another way`);
        shown = workspace.snapshots.length;
        t.set('snapshots', shown);
      }
      const released = workspace.rewind(to);
      if (!step.keep!) {
        t.note(`Rewind to s${to}: the pointer moves back, and the ${released} entries only the `
          + 'abandoned step made are released');
      }
      let stillSent = 0;
      for (let k = 0; k < sentRows.length; k++) {
        if (sentAfter[k] >= to && outbox !== null) {
          outbox.mark(sentRows[k], 0, 'target');
          stillSent += 1;
        }
      }
      if (stillSent > 0) {
        t.note('What was sent after that snapshot is not in the tree: the rewind restores every file and '
          + 'leaves the message sent');
      }
      continue;
    }
    const before = workspace.snapshot();
    if (workspace.snapshots.length !== shown) {
      shown = workspace.snapshots.length;
      t.set('snapshots', shown);
    }
    workspace.beginStep();
    if (kind === 'send' && outbox !== null) {
      const row = outbox.addRow(step.text!);
      outbox.set(row, 0, workspace.step);
      sentRows.push(row);
      sentAfter.push(before);
      continue;
    }
    const full = workspace.count(workspace.current);
    const paths = step.paths!;
    for (const path of paths) {
      workspace.write(path.split('/'));
    }
    const copied = workspace.fresh.length;
    const row = cost.addRow(`step ${workspace.step}: ${step.what!}`);
    cost.set(row, FILES, paths.length);
    cost.set(row, COPIED, copied);
    cost.set(row, FULL, full);
    copiedTotal += copied;
    fullTotal += full;
    if (copied === full) {
      t.note(`Every file changed, so every directory above them is copied too: ${copied} new entries, the `
        + 'same as a full copy. Nothing is shared with the snapshot');
    }
  }
  return [copiedTotal, fullTotal];
}

export function run(input: { workspace: EntrySpec; steps: Step[] }, t: Tracer): void {
  t.legend('frontier', 'New in this step');
  t.legend('target', 'Outside the workspace: a rewind cannot undo it');
  const workspace = new Workspace(t, input.workspace);
  const cost = t.table('cost', [], ['files written', 'entries copied', 'full copy']);
  const sends = input.steps.some((step) => step.do === 'send');
  const outbox = sends ? t.table('sent messages', [], ['step']) : null;
  const [copied, full] = runSteps(workspace, input.steps, cost, outbox, t);
  t.set('entries copied in all', copied);
  t.set('full copies would be', full);
  const files: [string, number][] = [];
  workspace.files(workspace.current, '', files);
  const changed = files.filter(([, version]) => version > 1).map(([path, version]) => `${path} v${version}`);
  const versions = [...workspace.snapshots];
  if (!versions.includes(workspace.current)) {
    versions.push(workspace.current);
  }
  let held = 0;
  for (const root of versions) {
    held += workspace.count(root);
  }
  t.note(`The workspace ends with ${changed.length > 0 ? changed.join(', ') : 'every file as it began'}. The `
    + `${versions.length} versions still kept (the snapshots and the workspace as it is now) are held in `
    + `${workspace.all.length} entries; as separate copies they would take ${held}`);
}
