// Git object store: every object is kept under the hash of its own content. A blob is the content of
// one file, a tree is a directory listing (names and the hashes of blobs), and a commit names one tree, its
// parent commits and a message. Writing content that is already there finds the same hash and stores
// nothing, so a commit that changes one file adds one blob, one tree and one commit, and shares the rest.
import { Tracer, type GraphSpec, type TracedGraph } from '#algoviz';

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

/** The objects, each found by the hash of its content. With a picture, every write is shown on it. */
class Store {
  hashes: number[] = [];
  contents: string[] = [];
  links: [number, number, string][] = []; // object, the object it names, and under which name
  touched: number[] = []; // the objects the commit being made has written or found
  found = 0; // how many writes found their object already stored
  picture: TracedGraph | null;
  t: Tracer;

  constructor(picture: TracedGraph | null, t: Tracer) {
    this.picture = picture;
    this.t = t;
  }

  /** Store this content under its hash, unless an object with that hash is already there. Return
   * the object's number. */
  put(content: string): number {
    const h = fold16(fnv1a(content));
    this.t.set('content', content);
    this.t.set('hash', hex4(h));
    for (let k = 0; k < this.hashes.length; k++) {
      if (this.hashes[k] === h) {
        this.found += 1;
        this.show(k, 'path');
        return k;
      }
    }
    this.hashes.push(h);
    this.contents.push(content);
    this.show(this.hashes.length - 1, 'done');
    return this.hashes.length - 1;
  }

  /** Record that object `source` names object `target`. This is already said by the content of
   * `source`; the list is kept for the picture. */
  link(source: number, target: number, name: string): void {
    this.links.push([source, target, name]);
    if (this.picture !== null) {
      this.picture.markEdge(source, target, 'visited');
      this.picture.labelEdge(source, target, name);
    }
  }

  show(k: number, state: string): void {
    this.touched.push(k);
    if (this.picture !== null) {
      this.picture.markNode(k, state);
    }
  }

  /** The commit is made: what it wrote or found is now simply in the store. */
  settle(): void {
    if (this.picture !== null) {
      for (const k of this.touched) {
        this.picture.markNode(k, 'visited');
      }
    }
    this.touched = [];
  }
}

/** The files in order of name (an insertion sort), so that one directory always gives one listing. */
function byName(files: [string, string][]): [string, string][] {
  const ordered = [...files];
  for (let i = 1; i < ordered.length; i++) {
    let j = i;
    while (j > 0 && ordered[j][0] < ordered[j - 1][0]) {
      [ordered[j], ordered[j - 1]] = [ordered[j - 1], ordered[j]];
      j -= 1;
    }
  }
  return ordered;
}

/** Write a snapshot: a blob for each file, a tree that lists them, and a commit that names the tree
 * and the parent commits. Return the commit object's number. */
function commit(store: Store, message: string, files: [string, string][], parents: number[]): number {
  let listing = 'tree';
  const names: string[] = []; // for each different blob in the tree, the file names it is listed under
  const blobs: number[] = [];
  for (const [name, content] of byName(files)) {
    const blob = store.put('blob ' + content);
    listing += ' ' + name + '=' + hex4(store.hashes[blob]);
    if (blobs.includes(blob)) {
      names[blobs.indexOf(blob)] += ', ' + name; // two files with the same content are one blob
    } else {
      blobs.push(blob);
      names.push(name);
    }
  }
  let stored = store.hashes.length;
  const tree = store.put(listing);
  if (tree === stored) { // a new tree
    for (let k = 0; k < blobs.length; k++) {
      store.link(tree, blobs[k], names[k]);
    }
  }
  let text = 'commit ' + message + ' tree=' + hex4(store.hashes[tree]);
  for (const parent of parents) {
    text += ' parent=' + hex4(store.hashes[parent]);
  }
  stored = store.hashes.length;
  const made = store.put(text);
  if (made === stored) {
    store.link(made, tree, 'tree');
    for (const parent of parents) {
      store.link(made, parent, 'parent');
    }
  }
  return made;
}

interface Step {
  name: string;
  branch: string;
  parents: string[];
  files: string[][];
}

/** Make every commit of the history, in order. Return the object number of each commit. */
function play(history: Step[], store: Store, t: Tracer): number[] {
  const made: number[] = [];
  const names = history.map((step) => step.name);
  for (const step of history) {
    const files: [string, string][] = step.files.map((file) => [file[0], file[1]]);
    const parents = step.parents.map((parent) => made[names.indexOf(parent)]);
    const before = store.hashes.length;
    const found = store.found;
    t.set('commit', step.name);
    made.push(commit(store, step.name, files, parents));
    t.set('objects stored', store.hashes.length);
    const wrote = store.hashes.length - before;
    if (store.found > found) {
      t.note(`${step.name} wrote ${wrote} new object${wrote !== 1 ? 's' : ''} and found `
        + `${store.found - found} already stored`);
    } else {
      t.note(`${step.name} wrote ${wrote} new objects: nothing it needed was stored yet`);
    }
    store.settle();
  }
  return made;
}

/** Where each object goes in the picture: commits in a row at the top, the tree of each under its
 * first commit, blobs along the bottom. */
function drawing(history: Step[], plan: Store, commits: number[]): GraphSpec {
  const count = plan.hashes.length;
  const x = new Array<number>(count).fill(0);
  const y = new Array<number>(count).fill(0);
  const isCommit = new Array<boolean>(count).fill(false);
  const isTree = new Array<boolean>(count).fill(false);
  for (let i = 0; i < commits.length; i++) {
    isCommit[commits[i]] = true;
    x[commits[i]] = (2 * i + 1) / (2 * commits.length);
    y[commits[i]] = history[i].branch === 'main' ? 0.08 : 0.3;
  }
  for (const [source, target, name] of plan.links) {
    if (name === 'tree' && !isTree[target]) {
      isTree[target] = true;
      x[target] = x[source];
      y[target] = 0.62;
    }
  }
  const blobs = count - commits.length - isTree.filter((tree) => tree).length;
  let seen = 0;
  for (let k = 0; k < count; k++) {
    if (!isCommit[k] && !isTree[k]) {
      x[k] = (2 * seen + 1) / (2 * blobs);
      y[k] = 0.94;
      seen += 1;
    }
  }
  const nodes = plan.hashes.map((h, k) => ({ label: hex4(h), x: x[k], y: y[k] }));
  const edges = plan.links.map(([source, target]) => [source, target]);
  return { directed: true, nodes, edges };
}

export function run(input: { commits: Step[] }, t: Tracer): void {
  t.legend('rejected', 'Not written yet');
  t.legend('done', 'Written by this commit');
  t.legend('path', 'Already stored: found by its hash, not written again');
  t.legend('visited', 'In the store');
  const history = input.commits;
  // A first run, not shown, finds out which objects there will be, so that the picture has a place for each.
  const plan = new Store(null, Tracer.none());
  const commits = play(history, plan, Tracer.none());
  const picture = t.graph('objects', drawing(history, plan, commits));
  for (let k = 0; k < picture.size(); k++) {
    picture.markNode(k, 'rejected');
  }
  const store = new Store(picture, t);
  play(history, store, t);
  let whole = 0;
  for (const step of history) {
    whole += 2 + step.files.length;
  }
  t.note(`${history.length} snapshot${history.length !== 1 ? 's' : ''} stored whole would be ${whole} objects. `
    + `Stored by content they are ${store.hashes.length}`);
}
