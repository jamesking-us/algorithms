// LZ78 compression: send each new phrase as the number of the longest phrase already known and one more character.
import type { TracedGrid, TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

const INDEX = 0; // the rows of the output table: one column for each pair sent
const CHAR = 1;
const NONE = '-'; // the character of a last pair that has none: the input ended inside a known phrase

/**
 * The phrases with their numbers, kept as a trie: the path from the root to a node spells its phrase.
 *
 * Phrase 0 is the empty phrase, at the root. A phrase one character longer is a child,
 * reached through a link named by that character.
 */
class Dictionary {
  readonly nodes: TracedNodes;
  readonly root: TracedNode;
  readonly phrases: string[] = ['']; // by number
  readonly byIndex: TracedNode[];

  constructor(t: Tracer) {
    this.nodes = t.nodes('dictionary', 'tree');
    this.root = this.nodes.create(0, '·');
    this.root.note('0');
    this.byIndex = [this.root];
  }

  /** Give the phrase of `parent` followed by `ch` the next number. */
  add(parent: TracedNode, ch: string): TracedNode {
    const index = this.phrases.length;
    const phrase = this.phrases[parent.peek()] + ch;
    const node = this.nodes.create(index, phrase);
    node.note(String(index));
    parent.setChild(ch, node);
    this.phrases.push(phrase);
    this.byIndex.push(node);
    return node;
  }
}

/** Read the longest known phrase plus one character, send that as a pair, and add it to the dictionary. */
function compress(source: TracedText, dictionary: Dictionary, output: TracedGrid): [number, string][] {
  const nodes = dictionary.nodes;
  const pairs: [number, string][] = [];
  const n = source.size();
  let start = 0; // where the current phrase begins
  let node = dictionary.root;
  nodes.pointer('phrase', node);
  for (let i = 0; i < n; i++) {
    const ch = source.get(i);
    const longer = node.child(ch);
    if (longer !== null) {
      node = longer; // the phrase so far, one character longer, is known: keep going
      nodes.pointer('phrase', node);
      source.range('phrase', start, i);
      continue;
    }
    // The longest known phrase followed by ch is new: send it as a pair and learn it.
    const index = node.value;
    output.set(INDEX, pairs.length, index);
    output.setText(CHAR, pairs.length, ch);
    pairs.push([index, ch]);
    dictionary.add(node, ch);
    source.range('encoded part', 0, i);
    if (i > start) {
      source.range('phrase', 0, -1);
    }
    start = i + 1;
    node = dictionary.root;
    nodes.pointer('phrase', node);
  }
  if (node !== dictionary.root) {
    // The input ended inside a phrase that is already known: send its number with no character.
    const index = node.value;
    output.set(INDEX, pairs.length, index);
    output.setText(CHAR, pairs.length, NONE);
    pairs.push([index, '']);
    source.range('encoded part', 0, n - 1);
    source.range('phrase', 0, -1);
  }
  nodes.drop('phrase');
  return pairs;
}

/** Rebuild the text from the pairs alone. Pair k teaches the decoder phrase k: phrase `index` plus the character. */
function decompress(output: TracedGrid, pairs: [number, string][], dictionary: Dictionary, decoded: TracedText, t: Tracer): string {
  const nodes = dictionary.nodes;
  dictionary.root.mark('visited');
  for (let k = 0; k < pairs.length; k++) {
    const index = output.get(INDEX, k);
    output.get(CHAR, k);
    const ch = pairs[k][1]; // the table shows the character; the pairs keep it
    nodes.pointer('pair', dictionary.byIndex[index]);
    decoded.append(dictionary.phrases[index] + ch);
    if (ch !== '') {
      dictionary.byIndex[k + 1].mark('visited'); // learned: phrase `index` followed by ch
    }
  }
  nodes.drop('pair');
  t.note(`The decoder rebuilt the text and learned the same ${dictionary.phrases.length - 1} phrases`);
  return decoded.toString();
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  const text = input.text;
  t.legend('visited', 'Learned');
  const source = t.text('input', text);
  const dictionary = new Dictionary(t);
  // At most one pair per character, so the output has room for as many pairs as the input has characters.
  const output = t.table('output', ['index', 'char'], Array.from({ length: text.length }, (_, k) => String(k + 1)));
  const pairs = compress(source, dictionary, output);
  t.note(`${text.length} characters became ${pairs.length} pairs`);
  const decoded = t.text('decoded', '');
  decompress(output, pairs, dictionary, decoded, t);
}
