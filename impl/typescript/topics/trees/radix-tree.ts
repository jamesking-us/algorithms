// A radix tree: a trie in which every chain of single children is squeezed into one link that carries a string.
import type { TracedNode, TracedNodes, Tracer } from '#algoviz';

const ALPHABET = 'abcdefghijklmnopqrstuvwxyz';

/** How many leading letters two strings share. */
function commonPrefix(a: string, b: string): number {
  let count = 0;
  while (count < a.length && count < b.length && a[count] === b[count]) {
    count += 1;
  }
  return count;
}

/**
 * Stores words: non-empty strings of lowercase letters.
 *
 * Every link carries one or more letters, and the links out of one node all begin with
 * different letters. Apart from the root, a node exists only where a word ends or where
 * two or more words part: no node is there just to pass one letter on.
 */
export class RadixTree {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly endsWord: boolean[] = []; // does a word end at this node? By node id.
  private readonly labels: string[][] = []; // by node id: the label of the link that starts with each letter, or ""
  private readonly marked: TracedNode[] = []; // word ends still marked by the last prefix query
  private inside = ''; // set by walk: the label of the link that the text ended inside, or ""
  private beyond = ''; // set by walk: the letters of that link that lie beyond the end of the text
  private readonly root: TracedNode;

  constructor(t: Tracer) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
    this.root = this.create();
  }

  /** Add a word. Returns false if it was already there. */
  insert(word: string): boolean {
    this.clearMarks();
    this.t.note(`Insert "${word}"`);
    let cur = this.root;
    this.nodes.pointer('cur', cur);
    let done = 0;
    while (done < word.length) {
      this.progress(word, done);
      const rest = word.slice(done);
      const label = this.labelFor(cur, rest[0]);
      if (label === '') {
        // Nothing below starts with the next letter: the whole rest becomes one new link.
        const leaf = this.create();
        this.link(cur, rest, leaf);
        cur = leaf;
        done = word.length;
      } else {
        const shared = commonPrefix(label, rest);
        let child = cur.child(label)!;
        if (shared < label.length) {
          child = this.split(cur, label, shared, rest);
        }
        cur = child;
        done += shared;
      }
      this.nodes.pointer('cur', cur);
    }
    this.progress(word, done);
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

  /** Put a node on the link `label` below `above`, after its first `shared` letters. Returns the new node. */
  split(above: TracedNode, label: string, shared: number, rest: string): TracedNode {
    const head = label.slice(0, shared);
    const tail = label.slice(shared);
    if (shared === rest.length) {
      this.t.note(`"${rest}" ends inside the link "${label}": split it into "${head}" and "${tail}" `
        + 'to make a node where the word ends');
    } else {
      this.t.note(`The link "${label}" and "${rest}" part after "${head}": split it into "${head}" and "${tail}"`);
    }
    const below = above.child(label)!;
    const middle = this.create();
    this.link(middle, tail, below);
    above.setChild(label, null);
    this.link(above, head, middle);
    return middle;
  }

  /** Is exactly this word stored? */
  contains(word: string): boolean {
    this.clearMarks();
    this.t.note(`Search for the word "${word}"`);
    const end = this.walk(word);
    let found = false;
    if (end !== null) {
      if (this.inside !== '') {
        this.t.note(`"${word}" ends inside the link "${this.inside}", where there is no node: it is not stored`);
      } else if (this.endsWord[end.id]) {
        found = true;
        this.t.note(`A word ends here: "${word}" is stored`);
      } else {
        this.t.note(`No word ends here: "${word}" is only the start of longer words`);
      }
    }
    this.nodes.drop('cur');
    return found;
  }

  /** Every stored word that begins with this prefix, in alphabetical order. */
  startsWith(prefix: string): string[] {
    this.clearMarks();
    this.t.note(`Find the words that start with "${prefix}"`);
    this.t.set('found', 'nothing');
    const found: string[] = [];
    const top = this.walk(prefix);
    if (top !== null) {
      if (this.inside !== '') {
        this.nodes.pointer('cur', top);
        this.t.note(`"${prefix}" ended inside the link "${this.inside}" above this node: every word at or below it `
          + `starts with "${prefix}"`);
      } else {
        this.t.note(`Every word at or below this node starts with "${prefix}"`);
      }
      this.collect(top, prefix + this.beyond, found);
    }
    this.nodes.drop('cur');
    return found;
  }

  /**
   * Follow `text` down from the root.
   *
   * Returns the node where it ends. If it ends inside a link, returns the node below that
   * link, and leaves the link's label in `inside` and its unused letters in `beyond`. Returns null
   * if the tree parts from the text.
   */
  walk(text: string): TracedNode | null {
    this.inside = '';
    this.beyond = '';
    let cur = this.root;
    this.nodes.pointer('cur', cur);
    let done = 0;
    while (done < text.length) {
      this.progress(text, done);
      const rest = text.slice(done);
      const label = this.labelFor(cur, rest[0]);
      if (label === '') {
        this.t.note(`No link below this node starts with "${rest[0]}": nothing stored starts with "${text}"`);
        return null;
      }
      const shared = commonPrefix(label, rest);
      if (shared < label.length && shared < rest.length) {
        this.t.note(`The link "${label}" and "${rest}" part after "${label.slice(0, shared)}": `
          + `nothing stored starts with "${text}"`);
        return null;
      }
      cur = cur.child(label)!;
      if (shared < label.length) {
        this.inside = label;
        this.beyond = label.slice(shared);
        done = text.length;
      } else {
        done += shared;
        this.nodes.pointer('cur', cur);
      }
    }
    this.progress(text, done);
    return cur;
  }

  /** Visit the subtree under `node`, whose path spells `text`, and add its words to `found` in order. */
  collect(node: TracedNode, text: string, found: string[]): void {
    if (this.endsWord[node.id]) {
      found.push(text);
      node.mark('path');
      this.marked.push(node);
      this.t.set('found', found.join(', '));
    }
    for (const letter of ALPHABET) {
      const label = this.labelFor(node, letter);
      if (label !== '') {
        const below = node.child(label)!;
        this.nodes.pointer('cur', below);
        this.collect(below, text + label, found);
      }
    }
  }

  /** A new node with no links. */
  create(): TracedNode {
    this.endsWord.push(false);
    this.labels.push(new Array<string>(ALPHABET.length).fill(''));
    return this.nodes.create(0, '·');
  }

  /** The label of the link below `node` that starts with `letter`, or "" if there is none. */
  labelFor(node: TracedNode, letter: string): string {
    return this.labels[node.id][letter.charCodeAt(0) - 'a'.charCodeAt(0)];
  }

  /** Hang `below` under `above` on a link that carries `label`, in place of any link with the same first letter. */
  link(above: TracedNode, label: string, below: TracedNode): void {
    this.labels[above.id][label.charCodeAt(0) - 'a'.charCodeAt(0)] = label;
    above.setChild(label, below);
  }

  /** Show how much of the text has been matched: a bar stands between the matched letters and the rest. */
  progress(text: string, done: number): void {
    this.t.set('matched', text.slice(0, done) + '|' + text.slice(done));
  }

  /** Turn the word ends that the last prefix query marked back into plain word ends. */
  clearMarks(): void {
    for (const node of this.marked) {
      node.mark('done');
    }
    this.marked.length = 0;
  }

  /** Every stored word in alphabetical order, untraced. */
  words(): string[] {
    const found: string[] = [];
    this.gather(this.root, '', found);
    return found;
  }

  gather(node: TracedNode, text: string, found: string[]): void {
    if (this.endsWord[node.id]) {
      found.push(text);
    }
    for (const letter of ALPHABET) {
      const label = this.labelFor(node, letter);
      if (label !== '') {
        this.gather(node.child(label)!, text + label, found);
      }
    }
  }
}

export function run(input: { operations: [string, string][] }, t: Tracer): void {
  const tree = new RadixTree(t);
  for (const [name, word] of input.operations) {
    if (name === 'insert') {
      tree.insert(word);
    } else if (name === 'contains') {
      tree.contains(word);
    } else if (name === 'starts_with') {
      tree.startsWith(word);
    }
  }
}
