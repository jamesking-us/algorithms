// Suffix automaton: the smallest automaton that accepts every substring of a text, built one character at a time.
import type { TracedGrid, TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

const LEN = 0; // the columns of the table of states
const LINK = 1;

/**
 * States joined by transitions, each labelled with a character.
 *
 * A state stands for a set of substrings that end at the same places in the text. `len` is
 * the length of the longest of them, and the suffix `link` leads to the state of the longest
 * suffix that ends at more places. Reading a substring from state 0 along the transitions
 * always ends in a state; reading anything else falls off.
 */
class SuffixAutomaton {
  private readonly t: Tracer;
  private readonly alphabet: string[];
  private readonly table: TracedGrid;
  readonly graph: TracedNodes;
  private readonly nodes: TracedNode[] = []; // node s is state s
  private last: number;

  constructor(text: TracedText, t: Tracer) {
    this.t = t;
    this.alphabet = [...new Set(text.toString())].sort((a, b) => (a < b ? -1 : a > b ? 1 : 0));
    const rows = Math.max(text.size() + 1, 2 * text.size() - 1); // the most states a text of n characters can need
    this.table = t.table('states', Array.from({ length: rows }, (_, s) => String(s)), ['len', 'link']);
    this.graph = t.nodes('automaton', 'tree');
    this.last = this.newState(0); // state 0 stands for the empty string
    this.table.set(0, LINK, -1);
  }

  private newState(length: number): number {
    const node = this.graph.create(this.nodes.length);
    this.nodes.push(node);
    this.table.set(node.id, LEN, length);
    return node.id;
  }

  /** The suffix link of state p, shown by moving the pointer `name` there (-1 from state 0). */
  private follow(p: number, name: string): number {
    p = this.table.get(p, LINK);
    if (p >= 0) {
      this.graph.pointer(name, this.nodes[p]);
    }
    return p;
  }

  /** Add one character to the end of the text read so far. */
  extend(letter: string): void {
    const lastLen = this.table.get(this.last, LEN);
    const cur = this.newState(lastLen + 1);
    this.graph.pointer('cur', this.nodes[cur]);
    // Every suffix of the old text that cannot yet be followed by the letter gets a transition to cur.
    let p = this.last;
    this.graph.pointer('p', this.nodes[p]);
    while (p >= 0 && this.nodes[p].child(letter) === null) {
      this.nodes[p].setChild(letter, this.nodes[cur]);
      p = this.follow(p, 'p');
    }
    if (p < 0) {
      this.table.set(cur, LINK, 0); // no shorter suffix occurred before: link to the empty string
    } else {
      const q = this.nodes[p].child(letter)!.id;
      this.graph.pointer('q', this.nodes[q]);
      const pLen = this.table.get(p, LEN);
      const qLen = this.table.get(q, LEN);
      if (pLen + 1 === qLen) {
        this.table.set(cur, LINK, q); // q's longest string is exactly the suffix: link to it
      } else {
        // q also holds longer strings that do not end here: split off a clone for the shorter ones.
        const clone = this.newState(pLen + 1);
        this.graph.pointer('clone', this.nodes[clone]);
        const qLink = this.table.get(q, LINK);
        this.table.set(clone, LINK, qLink);
        for (const c of this.alphabet) {
          const target = this.nodes[q].child(c);
          if (target !== null) {
            this.nodes[clone].setChild(c, target);
          }
        }
        while (p >= 0 && this.nodes[p].child(letter) === this.nodes[q]) {
          this.nodes[p].setChild(letter, this.nodes[clone]);
          p = this.follow(p, 'p');
        }
        this.table.set(q, LINK, clone);
        this.table.set(cur, LINK, clone);
        this.graph.drop('clone');
      }
      this.graph.drop('q');
    }
    this.graph.drop('p');
    this.last = cur;
    this.graph.pointer('last', this.nodes[cur]);
  }

  /** The states of the text's suffixes: last, and everything along its suffix links. */
  markSuffixes(): void {
    let p = this.last;
    while (p > 0) {
      this.nodes[p].mark('done');
      p = this.table.get(p, LINK);
    }
  }

  /** Each state s stands for len[s] - len[link[s]] different substrings, and no two states share one. */
  countDistinct(): number {
    let total = 0;
    for (let s = 1; s < this.nodes.length; s++) {
      const longest = this.table.get(s, LEN);
      const link = this.table.get(s, LINK);
      const shortest = this.table.get(link, LEN) + 1;
      total += longest - shortest + 1;
      this.t.set('distinct substrings', total);
    }
    return total;
  }
}

interface Input {
  text: string;
}

export function run(input: Input, t: Tracer): void {
  const text = t.text('text', input.text);
  const automaton = new SuffixAutomaton(text, t);
  for (let i = 0; i < text.size(); i++) {
    text.pointer('i', i);
    automaton.extend(text.get(i));
    text.range('read', 0, i);
  }
  text.pointer('i', -1);
  automaton.graph.drop('cur');
  t.note('Mark the final states: from last along the suffix links, the states that reading a suffix of the text ends in');
  automaton.markSuffixes();
  automaton.countDistinct();
}
