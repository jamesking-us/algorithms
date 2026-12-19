// Generating balanced parentheses: every string of n pairs, by backtracking on two counts.
//
// Add "(" while fewer than n have been opened, and ")" while fewer have been closed than opened.
// With `prune` false the second rule becomes "while fewer than n have been closed", and every
// complete string has to be checked at the end instead.
import type { TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

class Generator {
  private readonly n: number;
  private readonly prune: boolean;
  private readonly prefix: TracedText; // the string built so far, edited in place
  private readonly tree: TracedNodes; // one node per prefix tried: "(" to the left, ")" to the right
  private readonly t: Tracer;
  readonly found: string[] = [];

  constructor(n: number, prune: boolean, prefix: TracedText, tree: TracedNodes, t: Tracer) {
    this.n = n;
    this.prune = prune;
    this.prefix = prefix;
    this.tree = tree;
    this.t = t;
  }

  generate(node: TracedNode, opened: number, closed: number): void {
    this.t.enter('generate', { open: opened, close: closed });
    if (opened + closed === 2 * this.n) {
      if (this.prune || this.balanced()) {
        node.mark('done');
        this.found.push(this.prefix.toString());
        this.t.set('found', this.found.length);
      } else {
        node.mark('rejected');
      }
      this.t.exit();
      return;
    }
    if (opened < this.n) {
      this.extend(node, '(', opened + 1, closed);
    }
    const limit = this.prune ? opened : this.n;
    if (closed < limit) {
      this.extend(node, ')', opened, closed + 1);
    }
    this.t.exit();
  }

  /** Append the bracket, explore everything that follows it, then take it off again. */
  extend(node: TracedNode, bracket: string, opened: number, closed: number): void {
    const child = this.tree.create(0, bracket);
    if (bracket === '(') {
      node.left = child;
    } else {
      node.right = child;
    }
    this.prefix.append(bracket);
    this.generate(child, opened, closed);
    this.prefix.remove(this.prefix.size() - 1); // backtrack
  }

  /** Read the string left to right: is no ")" ever without an earlier "(" to match? */
  balanced(): boolean {
    let depth = 0;
    for (let i = 0; i < this.prefix.size(); i++) {
      depth += this.prefix.get(i) === '(' ? 1 : -1;
      if (depth < 0) {
        return false;
      }
    }
    return true;
  }
}

/** Every balanced string of n pairs of parentheses, in lexicographic order ("(" before ")"). */
export function balancedParentheses(n: number, prune: boolean, t: Tracer): string[] {
  const prefix = t.text('prefix', '');
  const tree = t.nodes('choices', 'tree');
  const generator = new Generator(n, prune, prefix, tree, t);
  generator.generate(tree.create(0, '*'), 0, 0);
  return generator.found;
}

export function run(input: { n: number; prune?: boolean }, t: Tracer): void {
  balancedParentheses(input.n, input.prune ?? true, t);
}
