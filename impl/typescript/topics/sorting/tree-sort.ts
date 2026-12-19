// Tree sort: insert every value into a binary search tree, then read the tree back in order.
import type { TracedArray, TracedNode, TracedNodes, Tracer } from '#algoviz';

export function treeSort(a: TracedArray, t: Tracer): void {
  const nodes = t.nodes('tree', 'tree');
  t.note('Insert each value into a binary search tree: smaller to the left, equal or larger to the right');
  let root: TracedNode | null = null;
  for (let i = 0; i < a.size(); i++) {
    a.pointer('next', i);
    const value = a.get(i);
    root = insert(nodes, root, value);
    a.mark(i, 'visited');
  }
  a.pointer('next', -1);
  t.note('Walk the tree in order (left subtree, node, right subtree) and write each value back');
  writeInOrder(a, nodes, root, 0);
  if (root !== null) {
    nodes.drop('cur');
  }
}

/** Add value below root, as a new leaf. Equal values go right, so the sort is stable. Returns the root. */
function insert(nodes: TracedNodes, root: TracedNode | null, value: number): TracedNode {
  if (root === null) {
    root = nodes.create(value);
    nodes.pointer('root', root);
    return root;
  }
  let cur = root;
  while (true) {
    nodes.pointer('cur', cur);
    if (value < cur.value) {
      if (cur.left === null) {
        cur.left = nodes.create(value);
        break;
      }
      cur = cur.left;
    } else {
      if (cur.right === null) {
        cur.right = nodes.create(value);
        break;
      }
      cur = cur.right;
    }
  }
  nodes.drop('cur');
  return root;
}

/** Write the subtree's values into a from position k, smallest first. Returns the next free position. */
function writeInOrder(a: TracedArray, nodes: TracedNodes, node: TracedNode | null, k: number): number {
  if (node === null) {
    return k;
  }
  k = writeInOrder(a, nodes, node.left, k);
  nodes.pointer('cur', node);
  const value = node.value;
  a.set(k, value);
  a.mark(k, 'done');
  node.mark('done');
  return writeInOrder(a, nodes, node.right, k + 1);
}

export function run(input: { values: number[] }, t: Tracer): void {
  treeSort(t.array('a', input.values), t);
}
