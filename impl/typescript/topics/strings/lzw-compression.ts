// LZW compression: grow a dictionary of phrases while coding, and send only the numbers of phrases.
import type { TracedList, TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

/**
 * The phrases with their codes, kept as a trie: the path from the root to a node spells its phrase.
 *
 * The node of a phrase is labelled with the phrase and shows its code beside it. A phrase
 * one character longer is a child of it, reached through a link named by that character.
 */
class Dictionary {
  readonly nodes: TracedNodes;
  readonly root: TracedNode;
  readonly phrases: string[] = []; // by code
  readonly byCode: TracedNode[] = [];

  constructor(alphabet: string, t: Tracer) {
    this.nodes = t.nodes('dictionary', 'tree');
    this.root = this.nodes.create(-1, '·');
    for (const ch of alphabet) {
      this.add(this.root, ch);
    }
  }

  /** Give the phrase of `parent` followed by `ch` the next free code. */
  add(parent: TracedNode, ch: string): TracedNode {
    const code = this.phrases.length;
    const phrase = (parent === this.root ? '' : this.phrases[parent.peek()]) + ch;
    const node = this.nodes.create(code, phrase);
    node.note(String(code));
    parent.setChild(ch, node);
    this.phrases.push(phrase);
    this.byCode.push(node);
    return node;
  }

  size(): number {
    return this.phrases.length;
  }
}

/** Read the longest phrase already in the dictionary, send its code, and add that phrase plus the next character. */
function compress(source: TracedText, dictionary: Dictionary, output: TracedList<number>): number[] {
  const nodes = dictionary.nodes;
  const n = source.size();
  let start = 0; // where the current phrase begins
  let node = dictionary.root.child(source.get(0))!;
  nodes.pointer('phrase', node);
  source.range('phrase', 0, 0);
  for (let i = 1; i < n; i++) {
    const ch = source.get(i);
    const longer = node.child(ch);
    if (longer !== null) {
      node = longer; // the phrase so far, one character longer, is known: keep going
      nodes.pointer('phrase', node);
      source.range('phrase', start, i);
      continue;
    }
    output.append(node.value); // the longest known phrase ends before i: send its code
    source.range('sent', 0, i - 1);
    dictionary.add(node, ch);
    start = i;
    node = dictionary.root.child(ch)!;
    nodes.pointer('phrase', node);
    source.range('phrase', i, i);
  }
  output.append(node.value);
  source.range('sent', 0, n - 1);
  source.range('phrase', 0, -1);
  nodes.drop('phrase');
  return output.toArray();
}

/**
 * Rebuild the text and, one step behind the encoder, the same dictionary.
 *
 * The decoder starts knowing only the single characters, marked as learned. Each code
 * teaches it one more phrase: the phrase before followed by the first character of this one.
 */
function decompress(codes: TracedList<number>, dictionary: Dictionary, alphabetSize: number, decoded: TracedText, t: Tracer): string {
  const nodes = dictionary.nodes;
  for (let code = 0; code < alphabetSize; code++) {
    dictionary.byCode[code].mark('visited');
  }
  let known = alphabetSize;
  let previous = '';
  for (let k = 0; k < codes.size(); k++) {
    const code = codes.get(k);
    t.set('code', code);
    let phrase: string;
    if (code < known) {
      phrase = dictionary.phrases[code];
    } else {
      // The encoder added this code just before sending it: the phrase before, plus its own first character.
      t.note(`Code ${code} is not known yet: it can only be ${previous} plus its own first character, ${previous[0]}`);
      phrase = previous + previous[0];
    }
    nodes.pointer('code', dictionary.byCode[code]);
    decoded.append(phrase);
    if (previous !== '') {
      dictionary.byCode[known].mark('visited'); // learned: the phrase before plus the first character of this one
      known += 1;
    }
    previous = phrase;
  }
  nodes.drop('code');
  t.set('code', null);
  t.note(`The decoder rebuilt the text and learned the same ${dictionary.size()} phrases`);
  return decoded.toString();
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  const text = input.text;
  const alphabet = [...new Set(text)].sort((a, b) => (a < b ? -1 : a > b ? 1 : 0)).join(''); // a real coder starts with all 256 byte values
  t.legend('visited', 'Learned');
  const source = t.text('input', text);
  const dictionary = new Dictionary(alphabet, t);
  const output = t.list('output');
  const codes = compress(source, dictionary, output);
  t.note(`${text.length} characters became ${codes.length} codes`);
  const decoded = t.text('decoded', '');
  decompress(output, dictionary, alphabet.length, decoded, t);
}
