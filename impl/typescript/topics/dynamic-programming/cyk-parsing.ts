// CYK parsing: decide whether a grammar in Chomsky normal form derives a sentence, shortest pieces first.
import type { TracedGrid, TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

type BinaryRule = [number, number, number];
type UnaryRule = [number, string];

/**
 * A grammar in Chomsky normal form. Every rule is either A -> B C (`binary`, as indices into
 * `nonterminals`) or A -> a (`unary`: a nonterminal index and one character). The first
 * nonterminal is the start symbol.
 */
class Parser {
  t: Tracer;
  nonterminals: string[];
  binary: BinaryRule[];
  unary: UnaryRule[];
  n: number;
  derives: TracedGrid;
  words: TracedText;

  constructor(t: Tracer, nonterminals: string[], binary: BinaryRule[], unary: UnaryRule[], sentence: string) {
    this.t = t;
    this.nonterminals = nonterminals;
    this.binary = binary;
    this.unary = unary;
    this.n = sentence.length;
    // One row per nonterminal and one column per piece of the sentence, shortest pieces first.
    // A 1 in row A, column "aab" means that A derives "aab".
    const pieces: string[] = [];
    for (let length = 1; length <= this.n; length++) {
      for (let start = 0; start < this.n - length + 1; start++) {
        pieces.push(sentence.slice(start, start + length));
      }
    }
    this.derives = t.table('derives', nonterminals, pieces);
    this.words = t.text('sentence', sentence);
  }

  /** The column of the piece that starts at `start` and is `length` characters long. */
  column(start: number, length: number): number {
    let before = 0;
    for (let shorter = 1; shorter < length; shorter++) {
      before += this.n - shorter + 1; // the number of pieces that are `shorter` long
    }
    return before + start;
  }

  /** Fill the table and report whether the start symbol derives the whole sentence. */
  parse(): boolean {
    for (let start = 0; start < this.n; start++) {
      const ch = this.words.get(start);
      for (const [head, terminal] of this.unary) {
        if (terminal === ch) {
          this.derives.set(head, this.column(start, 1), 1);
        }
      }
    }

    for (let length = 2; length <= this.n; length++) {
      for (let start = 0; start < this.n - length + 1; start++) {
        const piece = this.column(start, length);
        for (let split = 1; split < length; split++) { // the first `split` characters, then the rest
          this.words.range('left', start, start + split - 1);
          this.words.range('right', start + split, start + length - 1);
          const first = this.column(start, split);
          const rest = this.column(start + split, length - split);
          for (const [head, left, right] of this.binary) {
            if (this.derives.value(head, piece) === 0 && this.derives.get(left, first) === 1
                && this.derives.get(right, rest) === 1) {
              this.derives.set(head, piece, 1); // head -> left right fits this split
            }
          }
        }
      }
    }
    this.words.range('left', 1, 0);
    this.words.range('right', 1, 0);

    const whole = this.column(0, this.n);
    if (this.derives.value(0, whole) === 0) {
      this.derives.mark(0, whole, 'rejected');
      this.t.set('accepted', 'no');
      return false;
    }
    this.t.set('accepted', 'yes');
    const tree = this.t.nodes('parse tree', 'tree');
    this.grow(tree, tree.create(0, this.nonterminals[0]), 0, 0, this.n);
    return true;
  }

  /** Hang below `node` one way in which nonterminal `head` derives the piece, and mark the cells it uses. */
  grow(tree: TracedNodes, node: TracedNode, head: number, start: number, length: number): void {
    this.derives.mark(head, this.column(start, length), 'path');
    if (length === 1) {
      node.setChildren([tree.create(0, this.words.peek(start))]);
      return;
    }
    for (let split = 1; split < length; split++) {
      const first = this.column(start, split);
      const rest = this.column(start + split, length - split);
      for (const [ruleHead, left, right] of this.binary) {
        if (ruleHead === head && this.derives.value(left, first) === 1
            && this.derives.value(right, rest) === 1) {
          const leftNode = tree.create(0, this.nonterminals[left]);
          const rightNode = tree.create(0, this.nonterminals[right]);
          node.setChildren([leftNode, rightNode]);
          this.grow(tree, leftNode, left, start, split);
          this.grow(tree, rightNode, right, start + split, length - split);
          return;
        }
      }
    }
  }
}

/** The grammar in one line, such as "S -> A B | B C; A -> a". */
function describe(nonterminals: string[], binary: BinaryRule[], unary: UnaryRule[]): string {
  const lines: string[] = [];
  for (let k = 0; k < nonterminals.length; k++) {
    const options = binary.filter(([head]) => head === k).map(([, left, right]) => nonterminals[left] + ' ' + nonterminals[right]);
    options.push(...unary.filter(([head]) => head === k).map(([, terminal]) => terminal));
    if (options.length > 0) {
      lines.push(nonterminals[k] + ' -> ' + options.join(' | '));
    }
  }
  return lines.join('; ');
}

/**
 * Does the grammar derive the sentence? Rules come as names: ["S", "A", "B"] is S -> A B and
 * ["A", "a"] is A -> a. The sentence has at least one character.
 */
export function cyk(nonterminals: string[], binary: string[][], unary: string[][], sentence: string, t: Tracer): boolean {
  const binaryRules = binary.map(([h, l, r]): BinaryRule => [nonterminals.indexOf(h), nonterminals.indexOf(l), nonterminals.indexOf(r)]);
  const unaryRules = unary.map(([h, terminal]): UnaryRule => [nonterminals.indexOf(h), terminal]);
  t.note('Grammar: ' + describe(nonterminals, binaryRules, unaryRules));
  return new Parser(t, nonterminals, binaryRules, unaryRules, sentence).parse();
}

interface Input {
  nonterminals: string[];
  binary: string[][];
  unary: string[][];
  sentence: string;
}

export function run(input: Input, t: Tracer): void {
  cyk(input.nonterminals, input.binary, input.unary, input.sentence, t);
}
