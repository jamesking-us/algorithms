// Move-to-front coding: replace each character by its place in a list of symbols, then move it to the front.
import type { TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

/** A linked list of the symbols in the given order. Returns its head. */
function symbolList(alphabet: string, symbols: TracedNodes): TracedNode {
  const head = symbols.create(alphabet.charCodeAt(0), alphabet[0]);
  let last = head;
  for (const ch of alphabet.slice(1)) {
    const node = symbols.create(ch.charCodeAt(0), ch);
    last.next = node;
    last = node;
  }
  symbols.pointer('head', head);
  return head;
}

/** Unlink `node`, which follows `before`, and link it in at the front. Returns the new head. */
function toFront(symbols: TracedNodes, head: TracedNode, before: TracedNode | null, node: TracedNode): TracedNode {
  if (before === null) {
    return head; // it is the head already
  }
  before.next = node.next;
  node.next = head;
  symbols.pointer('head', node);
  return node;
}

/**
 * Write the place of each character in the list, which changes as it goes. Returns the list's final head.
 *
 * The places are written as digits, so the list may hold at most ten symbols.
 */
function encode(source: TracedText, symbols: TracedNodes, head: TracedNode, output: TracedText): TracedNode {
  for (let i = 0; i < source.size(); i++) {
    const ch = source.get(i);
    let before: TracedNode | null = null;
    let node = head;
    let index = 0;
    symbols.pointer('cur', node);
    while (node.value !== ch.charCodeAt(0)) { // walk down the list until the character is found
      before = node;
      node = node.next!;
      index += 1;
      symbols.pointer('cur', node);
    }
    output.append(String(index));
    head = toFront(symbols, head, before, node);
    source.mark(i, 'done');
  }
  symbols.drop('cur');
  return head;
}

/** Undo the coding with a list that starts the same way and makes exactly the same moves. */
function decode(output: TracedText, symbols: TracedNodes, head: TracedNode, decoded: TracedText): string {
  for (let k = 0; k < output.size(); k++) {
    const index = Number(output.get(k));
    let before: TracedNode | null = null;
    let node = head;
    symbols.pointer('cur', node);
    for (let step = 0; step < index; step++) {
      before = node;
      node = node.next!;
      symbols.pointer('cur', node);
    }
    decoded.append(String.fromCharCode(node.value));
    head = toFront(symbols, head, before, node);
  }
  symbols.drop('cur');
  return decoded.toString();
}

/** Free every node of the list. */
function release(symbols: TracedNodes, head: TracedNode): void {
  symbols.drop('head');
  let node: TracedNode | null = head;
  while (node !== null) {
    const after: TracedNode | null = node.next;
    symbols.free(node);
    node = after;
  }
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Encoded');
  const source = t.text('input', input.text);
  const output = t.text('output', '');
  output.align(source, 0);
  const alphabet = [...new Set(input.text)].sort((a, b) => (a < b ? -1 : a > b ? 1 : 0)).join(''); // a real coder starts with all 256 byte values
  const symbols = t.nodes('symbols', 'list');
  const head = encode(source, symbols, symbolList(alphabet, symbols), output);
  const zeros = [...output.toString()].filter((ch) => ch === '0').length;
  t.note(`Zeros, each the same character as the one before: ${zeros} of ${output.size()}`);
  release(symbols, head);
  t.note('The decoder starts from the same list as the encoder did');
  const decoded = t.text('decoded', '');
  decode(output, symbols, symbolList(alphabet, symbols), decoded);
  t.note(`Making the same moves, the decoder got back ${decoded.toString()}`);
}
