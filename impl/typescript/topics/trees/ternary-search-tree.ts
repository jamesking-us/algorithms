// A ternary search tree: a trie whose nodes hold one letter and three links, to smaller letters, to the next letter, and to larger letters.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const LESS = '<'; // to letters that come before this one, in the same position of a word
const MATCH = '='; // to the next letter of the words that have this letter here
const MORE = '>'; // to letters that come after this one, in the same position

/**
 * Stores words: non-empty strings of lowercase letters.
 *
 * Each node holds one letter (its value is the letter's character code). Along the
 * `<` and `>` links the letters of one position form a binary search tree; following
 * `=` moves on to the next position. A word is stored if its walk ends at a marked node.
 */
export class TernarySearchTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private root: TracedNode | null = null;
  private readonly endsWord: boolean[] = []; // does a word end at this node? By node id.
  private marked: TracedNode[] = []; // word ends the last prefix search marked as found

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
  }

  /** Add a word, creating the nodes its walk is missing. Returns false if it was already there. */
  insert(word: string): boolean {
    this.clearMarks();
    this.t.note(`Insert "${word}"`);
    if (this.root === null) {
      this.root = this.create(word[0]);
      this.nodes.pointer('root', this.root);
    }
    let cur = this.root;
    let i = 0;
    this.t.set('letter', word[i]);
    while (true) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      const letter = word.charCodeAt(i);
      let side: string;
      if (letter < here) {
        side = LESS;
      } else if (letter > here) {
        side = MORE;
      } else if (i === word.length - 1) {
        break; // the last letter matches: the word ends at this node
      } else {
        side = MATCH;
        i += 1;
        this.t.set('letter', word[i]);
      }
      let child = cur.child(side);
      if (child === null) {
        child = this.create(word[i]);
        cur.setChild(side, child);
      }
      cur = child;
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
    this.clearMarks();
    this.t.note(`Search for "${word}"`);
    const end = this.walk(word);
    const found = end !== null && this.endsWord[end.id];
    if (found) {
      this.t.note(`A word ends here: "${word}" is stored`);
    } else if (end !== null) {
      this.t.note(`No word ends here: "${word}" is only the start of longer words`);
    }
    if (this.root !== null) {
      this.nodes.drop('cur');
    }
    return found;
  }

  /** Every stored word that starts with `prefix`, in alphabetical order. */
  withPrefix(prefix: string): string[] {
    this.clearMarks();
    this.t.note(`Find the words that start with "${prefix}"`);
    const found: string[] = [];
    const end = this.walk(prefix);
    if (end !== null) {
      this.t.note(`Every word that starts with "${prefix}" ends at this node or below its "=" link`);
      if (this.endsWord[end.id]) {
        this.found(end, prefix, found);
      }
      this.collect(end.child(MATCH), prefix, found);
    }
    this.t.set('found', found.length > 0 ? found.join(', ') : 'none');
    if (this.root !== null) {
      this.nodes.drop('cur');
    }
    return found;
  }

  /** Follow the letters of `text` down from the root. Returns the node of its last letter, or null. */
  private walk(text: string): TracedNode | null {
    let cur = this.root;
    let i = 0;
    this.t.set('letter', text[i]);
    while (cur !== null) {
      this.nodes.pointer('cur', cur);
      const here = cur.value;
      const letter = text.charCodeAt(i);
      let side: string;
      if (letter < here) {
        side = LESS;
      } else if (letter > here) {
        side = MORE;
      } else if (i === text.length - 1) {
        return cur;
      } else {
        side = MATCH;
        i += 1;
        this.t.set('letter', text[i]);
      }
      const child: TracedNode | null = cur.child(side);
      if (child === null) {
        this.t.note(`No "${side}" link here: nothing stored starts with "${text.slice(0, i + 1)}"`);
      }
      cur = child;
    }
    return null;
  }

  /** Add every word in this subtree to `found`, in alphabetical order: `<` side, this node, `=` side, `>` side. */
  private collect(node: TracedNode | null, prefix: string, found: string[]): void {
    if (node === null) {
      return;
    }
    this.collect(node.child(LESS), prefix, found);
    this.nodes.pointer('cur', node);
    const word = prefix + String.fromCharCode(node.peek());
    if (this.endsWord[node.id]) {
      this.found(node, word, found);
    }
    this.collect(node.child(MATCH), word, found);
    this.collect(node.child(MORE), prefix, found);
  }

  private found(node: TracedNode, word: string, found: string[]): void {
    found.push(word);
    node.mark('path');
    this.marked.push(node);
  }

  private create(letter: string): TracedNode {
    this.endsWord.push(false);
    return this.nodes.create(letter.charCodeAt(0), letter);
  }

  /** Found words go back to being plain word ends. */
  private clearMarks(): void {
    for (const node of this.marked) {
      node.mark('done');
    }
    this.marked = [];
  }

  /** Every stored word in alphabetical order, untraced. */
  words(): string[] {
    const found: string[] = [];
    const walk = (node: TracedNode | null, prefix: string): void => {
      if (node === null) {
        return;
      }
      walk(node.child(LESS), prefix);
      const word = prefix + String.fromCharCode(node.peek());
      if (this.endsWord[node.id]) {
        found.push(word);
      }
      walk(node.child(MATCH), word);
      walk(node.child(MORE), prefix);
    };
    walk(this.root, '');
    return found;
  }
}

export function run(input: { operations: [string, string][] }, t: Tracer): void {
  const tree = new TernarySearchTree(t);
  for (const [name, word] of input.operations) {
    if (name === 'insert') {
      tree.insert(word);
    } else if (name === 'contains') {
      tree.contains(word);
    } else if (name === 'with_prefix') {
      tree.withPrefix(word);
    }
  }
}
