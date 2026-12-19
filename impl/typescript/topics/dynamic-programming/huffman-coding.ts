// Huffman coding: give frequent symbols short codes by joining the two lightest trees until one is left.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

/**
 * Join the trees of a forest, two at a time, into one Huffman tree and return its root.
 *
 * Every symbol starts as a tree of one leaf that weighs its frequency. There must be at least one symbol.
 */
function buildTree(symbols: string, frequencies: number[], forest: TracedNodes, t: Tracer): TracedNode {
  const made: TracedNode[] = []; // every node by its number, which is the order of creation
  const pending = t.priorityQueue('pending'); // node numbers, lightest tree first; ties go to the older node
  for (let k = 0; k < symbols.length; k++) {
    const leaf = forest.create(frequencies[k], symbols[k]);
    leaf.note(String(frequencies[k]));
    made.push(leaf);
    pending.push(leaf.id, frequencies[k]);
  }

  while (pending.size() > 1) {
    const first = made[pending.pop()];
    const lighter = first.value;
    const second = made[pending.pop()];
    const heavier = second.value;
    const parent = forest.create(lighter + heavier); // the two lightest trees become one
    parent.left = first;
    parent.right = second;
    made.push(parent);
    pending.push(parent.id, lighter + heavier);
  }
  const root = made[pending.pop()];
  forest.pointer('root', root);
  return root;
}

/** Read the codes off the tree: a step to the left is a 0, a step to the right is a 1. */
function assignCodes(node: TracedNode, code: string, codes: Map<string, string>, symbols: string): void {
  const left = node.left;
  const right = node.right;
  if (left === null || right === null) { // a leaf: the path that led here is its symbol's code
    const leafCode = code || '0'; // a lone symbol still needs one bit
    codes.set(symbols[node.id], leafCode);
    node.note(leafCode);
    node.mark('done');
    return;
  }
  assignCodes(left, code + '0', codes, symbols);
  assignCodes(right, code + '1', codes, symbols);
}

/**
 * Return the code of every symbol and the message written in those codes.
 *
 * The message may use only the given symbols.
 */
export function huffman(symbols: string, frequencies: number[], message: string, t: Tracer): [Map<string, string>, string] {
  const forest = t.nodes('tree', 'tree');
  const root = buildTree(symbols, frequencies, forest, t);
  const codes = new Map<string, string>();
  assignCodes(root, '', codes, symbols);

  let total = 0; // the bits needed for a text in which every symbol appears as often as its frequency says
  let fixed = 0; // the same text with a code of equal length for every symbol
  let width = 1;
  while ((1 << width) < symbols.length) {
    width++;
  }
  for (let k = 0; k < symbols.length; k++) {
    total += frequencies[k] * codes.get(symbols[k])!.length;
    fixed += frequencies[k] * width;
  }
  t.set('bits', total);
  t.set('fixed-length bits', fixed);

  const text = t.text('text', message);
  const code = t.text('code', '');
  for (let i = 0; i < text.size(); i++) {
    const symbol = text.get(i);
    code.append(codes.get(symbol)!);
  }
  return [codes, code.toString()];
}

export function run(input: { symbols: string; frequencies: number[]; message: string }, t: Tracer): void {
  huffman(input.symbols, input.frequencies, input.message, t);
}
