// Aho-Corasick: find every occurrence of several patterns in one pass over a text.
import type { TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

const ALPHABET = 'abcdefghijklmnopqrstuvwxyz';

/**
 * A trie of the patterns with a failure link at every node.
 *
 * The patterns are distinct, non-empty strings of lowercase letters. A node stands for the
 * string spelled on the way down to it, and its failure link leads to the node for the
 * longest proper suffix of that string that is also in the trie.
 */
class Automaton {
  private readonly t: Tracer;
  private readonly patterns: string[];
  private readonly nodes: TracedNodes;
  // Four facts about every node, by node id.
  private readonly spelled: string[] = []; // the letters from the root to the node
  private readonly ends: number[] = []; // the pattern that ends at the node, or -1
  private readonly fail: (TracedNode | null)[] = []; // where to carry on when no child fits
  private readonly output: (TracedNode | null)[] = []; // the nearest node along the failure links where a pattern ends
  private readonly root: TracedNode;

  constructor(patterns: string[], t: Tracer) {
    this.t = t;
    this.patterns = patterns;
    this.nodes = t.nodes('trie', 'tree');
    this.root = this.create('·', '');
    patterns.forEach((pattern, index) => this.insert(index, pattern));
    this.link();
  }

  private create(label: string, spelled: string): TracedNode {
    const node = this.nodes.create(0, label);
    this.spelled.push(spelled);
    this.ends.push(-1);
    this.fail.push(null);
    this.output.push(null);
    return node;
  }

  /** Add one pattern to the trie, as in any trie. */
  private insert(index: number, pattern: string): void {
    this.t.note(`Insert "${pattern}"`);
    let cur = this.root;
    this.nodes.pointer('cur', cur);
    for (const letter of pattern) {
      let child = cur.child(letter);
      if (child === null) {
        child = this.create(letter, this.spelled[cur.id] + letter);
        cur.setChild(letter, child);
      }
      cur = child;
      this.nodes.pointer('cur', cur);
    }
    this.ends[cur.id] = index;
    cur.mark('done');
  }

  /** Give every node its failure link, level by level, so that shorter strings come first. */
  private link(): void {
    this.t.note('Failure links, level by level. A node with no note falls back to the root');
    const queue = [this.root];
    let head = 0;
    while (head < queue.length) {
      const node = queue[head];
      head += 1;
      for (const letter of ALPHABET) {
        const child = node.child(letter);
        if (child === null) {
          continue;
        }
        this.nodes.pointer('cur', child);
        let target: TracedNode;
        if (node === this.root) {
          target = this.root; // one letter has no proper suffix but the empty string
          this.nodes.pointer('fall', target);
        } else {
          // The child's string is the parent's plus a letter, so its suffixes are the
          // parent's suffixes plus that letter: start from the parent's failure link.
          this.nodes.pointer('fall', this.fail[node.id]);
          target = this.step(this.fail[node.id]!, letter, 'fall');
        }
        this.fail[child.id] = target;
        if (target !== this.root) {
          child.note('→' + this.spelled[target.id]);
        }
        this.output[child.id] = this.ends[target.id] >= 0 ? target : this.output[target.id];
        queue.push(child);
      }
    }
    this.nodes.drop('fall');
    this.nodes.drop('cur');
  }

  /**
   * The node for the longest suffix of node's string plus `letter` that is in the trie.
   *
   * Follows the child for the letter if there is one; otherwise falls back along failure
   * links until there is one, or until the root. The pointer named `tag` shows the walk.
   */
  private step(node: TracedNode, letter: string, tag: string): TracedNode {
    while (node !== this.root && node.child(letter) === null) {
      node = this.fail[node.id]!;
      this.nodes.pointer(tag, node);
    }
    const child = node.child(letter);
    if (child !== null) {
      node = child;
      this.nodes.pointer(tag, node);
    }
    return node;
  }

  /** Every occurrence in the text, as (start position, index of the pattern), in the order found. */
  findAll(text: TracedText): [number, number][] {
    const found: [number, number][] = [];
    const shown: string[] = [];
    let cur = this.root;
    this.nodes.pointer('cur', cur);
    for (let i = 0; i < text.size(); i++) {
      text.pointer('i', i);
      const letter = text.get(i);
      cur = this.step(cur, letter, 'cur');
      // Every pattern that ends here is a suffix of what cur spells: cur itself, then the output links.
      let hit = this.ends[cur.id] >= 0 ? cur : this.output[cur.id];
      while (hit !== null) {
        const pattern = this.patterns[this.ends[hit.id]];
        const start = i - pattern.length + 1;
        found.push([start, this.ends[hit.id]]);
        shown.push(`${pattern} at ${start}`);
        this.nodes.pointer('hit', hit);
        text.range('match', start, i);
        this.t.set('matches', shown.join(', '));
        hit = this.output[hit.id];
      }
      if (this.ends[cur.id] >= 0 || this.output[cur.id] !== null) {
        this.nodes.drop('hit');
      }
    }
    return found;
  }
}

interface Input {
  text: string;
  patterns: string[];
}

export function run(input: Input, t: Tracer): void {
  const text = t.text('text', input.text);
  const automaton = new Automaton(input.patterns, t);
  const found = automaton.findAll(text);
  if (found.length === 0) {
    t.note('None of the patterns occurs in the text');
  }
}
