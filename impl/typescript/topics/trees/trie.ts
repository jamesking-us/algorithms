// A trie: a tree of letters in which the path from the root to a node spells a prefix.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const ALPHABET = 'abcdefghijklmnopqrstuvwxyz';

/** Stores words: non-empty strings of lowercase letters. */
export class Trie {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly endsWord: boolean[] = []; // does a word end at this node? By node id.
  private readonly root: TracedNode;

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('trie', 'tree');
    this.root = this.nodes.create(0, '·');
    this.endsWord.push(false);
  }

  /** Add a word. Returns false if it was already there. */
  insert(word: string): boolean {
    this.t.note(`Insert "${word}"`);
    let cur = this.root;
    this.nodes.pointer('cur', cur);
    for (const letter of word) {
      let child = cur.child(letter);
      if (child === null) {
        child = this.nodes.create(0, letter);
        this.endsWord.push(false);
        cur.setChild(letter, child);
      }
      cur = child;
      this.nodes.pointer('cur', cur);
    }
    const added = !this.endsWord[cur.id];
    if (added) {
      this.endsWord[cur.id] = true;
      cur.mark('done');
    } else {
      this.t.note(`"${word}" is already stored: nothing changes`);
    }
    this.nodes.drop('cur');
    return added;
  }

  /** Is exactly this word stored? */
  contains(word: string): boolean {
    this.t.note(`Search for the word "${word}"`);
    const end = this.walk(word);
    const found = end !== null && this.endsWord[end.id];
    if (found) {
      this.t.note(`A word ends here: "${word}" is stored`);
    } else if (end !== null) {
      this.t.note(`No word ends here: "${word}" is only the start of longer words`);
    }
    this.nodes.drop('cur');
    return found;
  }

  /** Does any stored word begin with this prefix? */
  startsWith(prefix: string): boolean {
    this.t.note(`Search for the prefix "${prefix}"`);
    const end = this.walk(prefix);
    if (end !== null) {
      this.t.note(`Every letter was matched: at least one word starts with "${prefix}"`);
    }
    this.nodes.drop('cur');
    return end !== null;
  }

  /** Follow the letters of `text` down from the root. Returns the node reached, or null. */
  walk(text: string): TracedNode | null {
    let cur = this.root;
    this.nodes.pointer('cur', cur);
    for (const letter of text) {
      const child = cur.child(letter);
      if (child === null) {
        this.t.note(`No "${letter}" below this node: nothing stored starts with "${text}"`);
        return null;
      }
      cur = child;
      this.nodes.pointer('cur', cur);
    }
    return cur;
  }

  /** Every stored word in alphabetical order, untraced. */
  words(): string[] {
    const found: string[] = [];
    this.collect(this.root, '', found);
    return found;
  }

  collect(node: TracedNode, prefix: string, found: string[]): void {
    if (this.endsWord[node.id]) {
      found.push(prefix);
    }
    for (const letter of ALPHABET) {
      const child = node.child(letter);
      if (child !== null) {
        this.collect(child, prefix + letter, found);
      }
    }
  }
}

export function run(input: { operations: [string, string][] }, t: Tracer): void {
  const trie = new Trie(t);
  for (const [name, word] of input.operations) {
    if (name === 'insert') {
      trie.insert(word);
    } else if (name === 'contains') {
      trie.contains(word);
    } else if (name === 'starts_with') {
      trie.startsWith(word);
    }
  }
}
