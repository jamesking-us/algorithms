// Recursive descent: one function per rule of the grammar, each calling the others, build the parse tree of an expression.
import type { TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

/** The input does not follow the grammar. */
class ParseError extends Error {}

/**
 * Parses and evaluates expressions of single digits, +, -, * and parentheses.
 *
 * expr   = term { ("+" | "-") term }
 * term   = factor { "*" factor }
 * factor = digit | "(" expr ")"
 *
 * Each rule is a method. A call of a method adds a node for its rule under the node of the
 * rule that called it, so the tree grows as the calls go deeper.
 */
class Parser {
  private readonly text: TracedText;
  private readonly t: Tracer;
  private pos = 0;
  private readonly tree: TracedNodes;
  private readonly pending: TracedNode[] = []; // the nodes of the rules still running, innermost last

  constructor(text: TracedText, t: Tracer) {
    this.text = text;
    this.t = t;
    this.tree = t.nodes('parse tree', 'tree');
  }

  /** The next character, or "" at the end of the input. */
  private peek(): string {
    return this.pos < this.text.size() ? this.text.get(this.pos) : '';
  }

  /** A new node, hung under `parent` after its other children. */
  private add(parent: TracedNode | null, label: string): TracedNode {
    const node = this.tree.create(0, label);
    if (parent !== null) {
      parent.setChildren([...parent.children(), node]);
    }
    return node;
  }

  private open(rule: string, parent: TracedNode | null): TracedNode {
    this.t.enter(rule, { pos: this.pos });
    const node = this.add(parent, rule);
    node.mark('active');
    this.pending.push(node);
    return node;
  }

  private close(node: TracedNode, value: number): void {
    node.note(`=${value}`);
    node.mark('done');
    this.pending.pop();
    this.t.exit();
  }

  /** Consume the next character, which the caller has checked, as a leaf of the tree. */
  private take(parent: TracedNode): string {
    const symbol = this.text.peek(this.pos);
    const leaf = this.add(parent, symbol);
    leaf.mark('done');
    this.text.mark(this.pos, 'done');
    this.pos += 1;
    this.text.pointer('pos', this.pos);
    return symbol;
  }

  private fail(expected: string): never {
    if (this.pos < this.text.size()) {
      this.text.mark(this.pos, 'rejected');
    }
    this.t.note(`Syntax error at position ${this.pos}: expected ${expected}`);
    throw new ParseError(`expected ${expected} at position ${this.pos}`);
  }

  /** After an error, the rules still running fail too, innermost first. */
  abandon(): void {
    while (this.pending.length > 0) {
      this.pending.pop()!.mark('rejected');
      this.t.exit();
    }
  }

  /** The value of the whole input. Throws ParseError if it is not an expression. */
  parse(): number {
    this.text.pointer('pos', 0);
    const value = this.expr(null);
    if (this.pos < this.text.size()) {
      this.fail('an operator or the end');
    }
    return value;
  }

  private expr(parent: TracedNode | null): number {
    const node = this.open('expr', parent);
    let value = this.term(node);
    while (['+', '-'].includes(this.peek())) {
      const op = this.take(node);
      const right = this.term(node);
      value = op === '+' ? value + right : value - right;
    }
    this.close(node, value);
    return value;
  }

  private term(parent: TracedNode): number {
    const node = this.open('term', parent);
    let value = this.factor(node);
    while (this.peek() === '*') {
      this.take(node);
      value *= this.factor(node);
    }
    this.close(node, value);
    return value;
  }

  private factor(parent: TracedNode): number {
    const node = this.open('factor', parent);
    const ahead = this.peek();
    let value: number;
    if (ahead === '(') {
      this.take(node);
      value = this.expr(node);
      if (this.peek() !== ')') {
        this.fail(')');
      }
      this.take(node);
    } else if (ahead !== '' && '0' <= ahead && ahead <= '9') {
      value = this.take(node).charCodeAt(0) - '0'.charCodeAt(0);
    } else {
      this.fail('a digit or (');
    }
    this.close(node, value);
    return value;
  }
}

interface Input {
  expression: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Being parsed');
  t.legend('done', 'Parsed');
  t.legend('rejected', 'Failed');
  const text = t.text('input', input.expression);
  const parser = new Parser(text, t);
  let value: number;
  try {
    value = parser.parse();
  } catch (error) {
    if (!(error instanceof ParseError)) {
      throw error;
    }
    parser.abandon();
    return;
  }
  t.set('value', value);
}
