// A Merkle tree: a tree of hashes over a list of data blocks, whose root stands for all of them.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const OFFSET = 2166136261; // where the 32-bit FNV-1a hash starts
const PRIME = 16777619; // what it multiplies by after every byte
const LEAF = 0; // the first byte hashed for a block
const INNER = 1; // the first byte hashed for a pair of hashes
const HEX = '0123456789abcdef';

/** One step of FNV-1a: fold one byte into a 32-bit state. The product would pass 2^53, so it is taken mod 2^32 by Math.imul. */
function mix(state: number, byte: number): number {
  return Math.imul(state ^ byte, PRIME) >>> 0;
}

/** Fold a 32-bit state into the 16 bits that this tree stores and shows. */
function fold(state: number): number {
  return (state >>> 16) ^ (state & 0xffff);
}

/** The hash of a data block: a string of ASCII characters. */
function hashBlock(block: string): number {
  let state = mix(OFFSET, LEAF);
  for (let i = 0; i < block.length; i++) {
    state = mix(state, block.charCodeAt(i));
  }
  return fold(state);
}

/** The hash of two hashes, in this order. */
function hashPair(left: number, right: number): number {
  let state = mix(OFFSET, INNER);
  state = mix(state, left >> 8);
  state = mix(state, left & 0xff);
  state = mix(state, right >> 8);
  state = mix(state, right & 0xff);
  return fold(state);
}

/** A 16-bit hash as four hexadecimal digits. */
function hex4(value: number): string {
  return HEX[(value >> 12) & 15] + HEX[(value >> 8) & 15] + HEX[(value >> 4) & 15] + HEX[value & 15];
}

/** One step of a proof: a sibling hash and whether it is on the left. */
type Step = [sibling: TracedNode, onLeft: boolean];

/**
 * A hash tree over a fixed list of blocks. Every leaf holds the hash of a block, every other node the hash of its two children.
 *
 * A node over n > 1 blocks puts the largest power of two below n on its left and the rest
 * on its right. A block left over at the end of a level is therefore not paired with a
 * copy of itself: it moves up unchanged until it has a partner.
 */
export class MerkleTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly leaves: TracedNode[] = []; // the leaf of each block, by block number
  private readonly parents: (TracedNode | null)[] = []; // by node id
  private readonly sizes: number[] = []; // how many blocks lie under each node, by node id
  private readonly marked: TracedNode[] = []; // nodes still marked by the last operation
  private compared = 0; // how many pairs of nodes the last comparison of two trees looked at
  readonly root: TracedNode;

  constructor(t: Tracer, id: string, blocks: readonly string[]) {
    this.t = t;
    this.nodes = t.nodes(id, 'tree');
    this.root = this.build(blocks, 0, blocks.length);
    this.nodes.pointer('root', this.root);
  }

  /** Build the subtree over `count` blocks starting at block `first`. Returns its top node. */
  build(blocks: readonly string[], first: number, count: number): TracedNode {
    if (count === 1) {
      const leaf = this.create(hashBlock(blocks[first]), 1);
      leaf.note(blocks[first]);
      this.leaves.push(leaf);
      return leaf;
    }
    let half = 1;
    while (half * 2 < count) {
      half *= 2;
    }
    const left = this.build(blocks, first, half);
    const right = this.build(blocks, first + half, count - half);
    if (count - half < half) {
      this.t.note(`The left side takes ${half} of these ${count} blocks and the right side the other ${count - half}: `
        + 'the shorter subtree is paired as it is, not padded with copies');
    }
    const leftHash = left.value;
    const rightHash = right.value;
    const top = this.create(hashPair(leftHash, rightHash), count);
    top.right = right;
    top.left = left;
    this.parents[left.id] = top;
    this.parents[right.id] = top;
    return top;
  }

  /**
   * The inclusion proof for block `index`: the sibling at every level from its leaf up to the root.
   *
   * Each step also says whether the sibling is on the left. The proof holds one hash for
   * each level, however many blocks there are.
   */
  prove(index: number): Step[] {
    this.clearMarks();
    this.t.note(`Prove that block ${index} is in the tree: collect the sibling of every node on the way up`);
    const proof: Step[] = [];
    let shown = '';
    let node = this.leaves[index];
    this.mark(node, 'target');
    while (node !== this.root) {
      const above = this.parents[node.id]!;
      const onLeft = above.right === node;
      const sibling = (onLeft ? above.left : above.right)!;
      this.mark(sibling, 'frontier');
      proof.push([sibling, onLeft]);
      shown += (shown !== '' ? ', ' : '') + (onLeft ? 'left ' : 'right ') + hex4(sibling.peek());
      this.t.set('proof', shown);
      node = above;
      this.mark(node, 'path');
    }
    return proof;
  }

  /**
   * Does `block` with this proof lead to the root?
   *
   * The answer comes from the block, the proof hashes and the root hash only. `index` is
   * used just to show the verdict on the leaf that the proof was made for.
   */
  verify(index: number, block: string, proof: readonly Step[]): boolean {
    this.t.note(`Verify "${block}": hash it, then combine with each proof hash in turn`);
    let current = hashBlock(block);
    this.t.set('hash', hex4(current));
    for (const [sibling, onLeft] of proof) {
      const other = sibling.value;
      current = onLeft ? hashPair(other, current) : hashPair(current, other);
      this.t.set('hash', hex4(current));
    }
    const expected = this.root.value;
    const accepted = current === expected;
    if (accepted) {
      this.t.note(`${hex4(current)} is the root: "${block}" is the block that was hashed into the tree`);
      this.mark(this.leaves[index], 'done');
    } else {
      this.t.note(`${hex4(current)} is not the root ${hex4(expected)}: "${block}" is not what was hashed into the tree`);
      this.mark(this.leaves[index], 'rejected');
    }
    return accepted;
  }

  /** The numbers of the blocks in which a tree over equally many blocks differs from this one. */
  differences(other: MerkleTree): number[] {
    this.clearMarks();
    this.t.note('Compare the two trees from the roots down: equal hashes mean equal blocks below');
    const found: number[] = [];
    this.compared = 0;
    this.compare(this.root, other.root, 0, found);
    return found;
  }

  /** Compare two nodes in the same place in the two trees, over the blocks from `first` on. */
  compare(mine: TracedNode, theirs: TracedNode, first: number, found: number[]): void {
    const myHash = mine.value;
    const theirHash = theirs.value;
    this.compared += 1;
    this.t.set('compared', this.compared);
    if (myHash === theirHash) {
      // Everything below is the same: there is nothing to look for here.
      this.mark(mine, 'rejected');
      theirs.mark('rejected');
      return;
    }
    const left = mine.left;
    if (left === null) {
      this.mark(mine, 'target');
      theirs.mark('target');
      found.push(first);
      this.t.note(`Block ${first} differs`);
      return;
    }
    this.mark(mine, 'path');
    theirs.mark('path');
    this.compare(left, theirs.left!, first, found);
    this.compare(mine.right!, theirs.right!, first + this.sizes[left.id], found);
  }

  /** A new node that holds a hash and stands over `size` blocks. */
  create(value: number, size: number): TracedNode {
    this.parents.push(null);
    this.sizes.push(size);
    return this.nodes.create(value, hex4(value));
  }

  /** Mark a node until the next operation clears it. */
  mark(node: TracedNode, state: string): void {
    node.mark(state);
    if (!this.marked.includes(node)) {
      this.marked.push(node);
    }
  }

  /** Remove the marks the last operation left. */
  clearMarks(): void {
    for (const node of this.marked) {
      node.mark('idle');
    }
    this.marked.length = 0;
  }
}

interface Input {
  blocks: string[];
  operations: [string, ...(number | string)[]][];
  copy: string[];
}

export function run(input: Input, t: Tracer): void {
  const blocks = input.blocks;
  const tree = new MerkleTree(t, 'tree', blocks);
  t.set('root', hex4(tree.root.peek()));
  let proved = 0; // the block that the last proof was made for
  let proof: Step[] = [];
  for (const operation of input.operations) {
    if (operation[0] === 'prove') {
      proved = operation[1] as number;
      proof = tree.prove(proved);
    } else if (operation[0] === 'verify') {
      tree.verify(proved, operation[1] as string, proof);
    }
  }
  // A second tree over as many blocks, to be compared with the first.
  const copy = input.copy;
  if (copy.length === blocks.length) {
    const other = new MerkleTree(t, 'copy', copy);
    tree.differences(other);
  }
}
