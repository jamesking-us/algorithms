// Merkle tree sync: two machines each hold a copy of the same set of files and want to find the files
// that differ without sending them all. Each side summarises its copy as a tree of hashes: a leaf is the
// hash of one file, and every node above is the hash of its two children. Compare the roots; where two
// hashes are equal everything below is equal and is skipped, and where they differ the comparison moves
// down to the children, until it reaches the files that differ.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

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

/** A hash tree over the slots of a fixed list of file names. The shape depends only on the number
 * of names, so two machines that agree on the names build trees whose nodes correspond one to one.
 * Nodes are numbered in the order they are finished: children before their parent, the root last. */
class HashTree {
  hash: number[] = [];
  left: number[] = []; // the children of each node, or -1 for a leaf
  right: number[] = [];
  file: number[] = []; // the first file under each node: for a leaf, its own
  root: number;

  constructor(names: string[], contents: string[]) {
    this.root = this.build(names, contents, 0, names.length);
  }

  /** Build the subtree over `count` files starting at file `first`. Return its top node. */
  build(names: string[], contents: string[], first: number, count: number): number {
    if (count === 1) {
      // A leaf hashes the name with the content; a file that is absent has empty content.
      return this.add(fold16(fnv1a(names[first] + '=' + contents[first])), -1, -1, first);
    }
    const half = Math.floor((count + 1) / 2);
    const left = this.build(names, contents, first, half);
    const right = this.build(names, contents, first + half, count - half);
    return this.add(fold16(fnv1a(hex4(this.hash[left]) + hex4(this.hash[right]))), left, right, first);
  }

  add(h: number, left: number, right: number, file: number): number {
    this.hash.push(h);
    this.left.push(left);
    this.right.push(right);
    this.file.push(file);
    return this.hash.length - 1;
  }
}

/** Draw a tree: one traced node per tree node, showing its hash, with the file name under a leaf. */
function draw(tree: HashTree, names: string[], nodes: TracedNodes): TracedNode[] {
  const picture: TracedNode[] = [];
  for (let k = 0; k < tree.hash.length; k++) {
    const node = nodes.create(tree.hash[k], hex4(tree.hash[k]));
    if (tree.left[k] < 0) {
      node.note(names[tree.file[k]]);
    } else {
      node.left = picture[tree.left[k]];
      node.right = picture[tree.right[k]];
    }
    picture.push(node);
  }
  return picture;
}

class Sync {
  ours: HashTree;
  theirs: HashTree;
  picture: TracedNode[];
  t: Tracer;
  compared = 0; // how many hashes have been asked for and compared
  differing: number[] = []; // the files found to differ

  constructor(ours: HashTree, theirs: HashTree, picture: TracedNode[], t: Tracer) {
    this.ours = ours;
    this.theirs = theirs;
    this.picture = picture;
    this.t = t;
  }

  /** Compare one node of our tree with the same node of theirs, and go down only if they differ. */
  compare(node: number): void {
    const mine = this.picture[node].value;
    const yours = this.theirs.hash[node]; // in a real sync this is one request to the other machine
    this.compared += 1;
    this.t.set('their hash', hex4(yours));
    this.t.set('hashes compared', this.compared);
    if (mine === yours) {
      this.picture[node].mark('done'); // everything below is the same: skip it
    } else if (this.ours.left[node] < 0) {
      this.picture[node].mark('target');
      this.differing.push(this.ours.file[node]);
    } else {
      this.picture[node].mark('path');
      this.compare(this.ours.left[node]);
      this.compare(this.ours.right[node]);
    }
  }
}

export function run(input: { names: string[]; ours: string[]; theirs: string[] }, t: Tracer): void {
  t.legend('done', 'Same hash: skip everything below');
  t.legend('path', 'Hashes differ: look below');
  t.legend('target', 'This file differs');
  const names = input.names;
  const ours = new HashTree(names, input.ours);
  const theirs = new HashTree(names, input.theirs);
  const picture = draw(ours, names, t.nodes('our tree', 'tree'));
  const sync = new Sync(ours, theirs, picture, t);
  sync.compare(ours.root);
  const files = names.length;
  if (sync.differing.length === 0) {
    t.note(`The roots are equal, so all ${files} files are: one comparison instead of ${files}`);
    return;
  }
  for (const file of sync.differing) {
    if (input.ours[file] === '') {
      t.note(`File ${names[file]} exists only on their side: fetch it`);
    } else if (input.theirs[file] === '') {
      t.note(`File ${names[file]} exists only on our side: send it`);
    }
  }
  const found = sync.differing.map((file) => names[file]).join(', ');
  t.note(`${sync.compared} hashes compared to find ${sync.differing.length} of ${files} files that differ (${found}). `
    + `Comparing the hash of every file takes ${files}`);
}
