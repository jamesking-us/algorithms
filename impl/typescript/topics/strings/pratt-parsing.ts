// Pratt parsing: one loop parses every operator. Each operator has a left and a right binding
// power; the loop keeps extending the expression on its left while the next operator binds at
// least as tightly as the caller asked for. The tree is then compiled to the bytecode of a stack
// machine, which runs it.
//
// Expressions hold whole numbers, + - * ^, prefix minus, parentheses and calls of max, min and abs.
import type { TracedGrid, TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

const LEFT = 0; // the columns of the binding power table
const RIGHT = 1;
const ROWS = ['+ -', '*', '^', 'prefix -', 'call ('];
const ADD = 0;
const MUL = 1;
const POW = 2;
const PREFIX = 3;
const CALL = 4;
const POWERS: [number, number][] = [[10, 11], [20, 21], [31, 30], [0, 25], [40, 0]]; // ^ binds right to left: its right power is lower
const OPCODES = new Map<string, string>([['+', 'add'], ['-', 'sub'], ['*', 'mul'], ['^', 'pow']]);

type Token = [string, number, number];
type Instruction = [string, number];

function isDigit(ch: string): boolean {
  return '0' <= ch && ch <= '9';
}

function isAlpha(ch: string): boolean {
  return ('a' <= ch && ch <= 'z') || ('A' <= ch && ch <= 'Z');
}

function isNumber(token: string): boolean {
  return token !== '' && [...token].every(isDigit);
}

function isName(token: string): boolean {
  return token !== '' && [...token].every(isAlpha);
}

/** The tokens of the source, each with where it starts and ends (inclusive). */
function tokenize(source: string): Token[] {
  const tokens: Token[] = [];
  let i = 0;
  while (i < source.length) {
    const start = i;
    if (source[i] === ' ') {
      i += 1;
      continue;
    }
    if (isDigit(source[i])) {
      while (i < source.length && isDigit(source[i])) {
        i += 1;
      }
    } else if (isAlpha(source[i])) {
      while (i < source.length && isAlpha(source[i])) {
        i += 1;
      }
    } else {
      i += 1;
    }
    tokens.push([source.slice(start, i), start, i - 1]);
  }
  return tokens;
}

/** Parses the tokens into a tree of nodes, reading binding powers from the table. */
class Parser {
  private readonly text: TracedText;
  private readonly powers: TracedGrid;
  private readonly t: Tracer;
  private readonly tokens: Token[];
  private next = 0;
  private readonly tree: TracedNodes;
  readonly kinds = new Map<number, string>(); // what each node of the tree stands for, by node id
  readonly labels = new Map<number, string>(); // and the text it shows

  constructor(text: TracedText, powers: TracedGrid, t: Tracer) {
    this.text = text;
    this.powers = powers;
    this.t = t;
    this.tokens = tokenize(text.toString());
    this.tree = t.nodes('tree', 'tree');
  }

  private peek(): string {
    return this.next < this.tokens.length ? this.tokens[this.next][0] : '';
  }

  /** Consume the next token and show it consumed. */
  private take(): string {
    const [token, start, end] = this.tokens[this.next];
    this.next += 1;
    this.text.range('token', start, end);
    for (let i = start; i <= end; i++) {
      this.text.mark(i, 'done');
    }
    return token;
  }

  private expect(token: string): void {
    if (this.peek() !== token) {
      throw new Error(`expected '${token}' at token ${this.next}`);
    }
    this.take();
  }

  private node(kind: string, label: string, value: number, children: TracedNode[]): TracedNode {
    const made = this.tree.create(value, label);
    this.kinds.set(made.id, kind);
    this.labels.set(made.id, label);
    if (children.length > 0) {
      made.setChildren(children);
    }
    return made;
  }

  /** Parse an expression whose operators all bind at least `minPower` tightly to their left. */
  private expression(minPower: number): TracedNode {
    this.t.enter('expression', { min_power: minPower });
    const token = this.take();
    // The token that starts an expression: a number, a name, a prefix minus or an opening parenthesis.
    let left: TracedNode;
    if (isNumber(token)) {
      left = this.node('number', token, Number(token), []);
    } else if (isName(token)) {
      left = this.node('name', token, 0, []);
    } else if (token === '-') {
      const power = this.powers.get(PREFIX, RIGHT);
      const negation = this.node('neg', 'neg', 0, []);
      const operand = this.expression(power);
      negation.setChildren([operand]);
      left = negation;
    } else if (token === '(') {
      left = this.expression(0);
      this.expect(')');
    } else {
      throw new Error(`unexpected '${token}'`);
    }
    // Operators that follow: each takes what is on its left if it binds tightly enough.
    while (['+', '-', '*', '^', '('].includes(this.peek())) {
      const operator = this.peek();
      const row = operator === '(' ? CALL : (operator === '+' || operator === '-' ? ADD : (operator === '*' ? MUL : POW));
      const power = this.powers.get(row, LEFT);
      if (power < minPower) {
        // The operator waiting in the caller binds more tightly: it takes `left`.
        this.t.note(`${operator} binds with ${power} < ${minPower}: return, and the operator before takes the operand`);
        break;
      }
      this.take();
      if (operator === '(') {
        const call = this.node('call', this.labels.get(left.id)! + '()', 0, [left]);
        const args = [left];
        if (this.peek() !== ')') {
          args.push(this.expression(0));
          call.setChildren([...args]);
          while (this.peek() === ',') {
            this.take();
            args.push(this.expression(0));
            call.setChildren([...args]);
          }
        }
        this.expect(')');
        left = call;
      } else {
        const rightPower = this.powers.get(row, RIGHT);
        const binary = this.node('binary', operator, 0, [left]);
        const right = this.expression(rightPower);
        binary.setChildren([left, right]);
        left = binary;
      }
    }
    this.t.exit();
    return left;
  }

  parse(): TracedNode {
    const root = this.expression(0);
    if (this.next < this.tokens.length) {
      throw new Error(`unexpected '${this.peek()}' after the expression`);
    }
    this.text.range('token', 1, 0);
    return root;
  }
}

/** Post-order: the code of the operands, then the instruction that combines them. */
function compileTree(node: TracedNode, parser: Parser, code: TracedGrid, program: Instruction[]): void {
  const kind = parser.kinds.get(node.id);
  const children = node.children();
  if (kind === 'number') {
    emit(code, program, 'push', node.peek());
  } else if (kind === 'neg') {
    compileTree(children[0], parser, code, program);
    emit(code, program, 'neg', 0);
  } else if (kind === 'binary') {
    compileTree(children[0], parser, code, program);
    compileTree(children[1], parser, code, program);
    emit(code, program, OPCODES.get(parser.labels.get(node.id)!)!, 0);
  } else if (kind === 'call') {
    for (const argument of children.slice(1)) {
      compileTree(argument, parser, code, program);
    }
    children[0].mark('path'); // the name of the function, compiled into the call instruction
    emit(code, program, parser.labels.get(children[0].id)!, children.length - 1);
  } else {
    throw new Error(`${parser.labels.get(node.id)} is not called`);
  }
  node.mark('path');
}

/** Append an instruction: its operation and, for push and calls, its argument. */
function emit(code: TracedGrid, program: Instruction[], op: string, argument: number): void {
  const row = code.addRow(String(program.length));
  code.setText(row, 0, op);
  if (op === 'push' || ['max', 'min', 'abs'].includes(op)) {
    code.set(row, 1, argument);
  }
  program.push([op, argument]);
}

function power(base: number, exponent: number): number {
  let result = 1;
  for (let k = 0; k < exponent; k++) {
    result *= base;
  }
  return result;
}

/** Run the bytecode: every instruction takes its operands off the stack and pushes its result. */
function execute(code: TracedGrid, program: Instruction[], t: Tracer): number {
  const stack = t.stack('stack');
  for (let pc = 0; pc < program.length; pc++) {
    if (pc > 0) {
      code.mark(pc - 1, 0, 'done');
    }
    code.mark(pc, 0, 'active');
    const [op, argument] = program[pc];
    if (op === 'push') {
      stack.push(argument);
    } else if (op === 'neg') {
      stack.push(-stack.pop());
    } else if (['max', 'min', 'abs'].includes(op)) {
      let best = stack.pop();
      for (let k = 0; k < argument - 1; k++) {
        const value = stack.pop();
        if ((op === 'max' && value > best) || (op === 'min' && value < best)) {
          best = value;
        }
      }
      if (op === 'abs' && best < 0) {
        best = -best;
      }
      stack.push(best);
    } else {
      const b = stack.pop(); // the right operand is on top
      const a = stack.pop();
      if (op === 'add') {
        stack.push(a + b);
      } else if (op === 'sub') {
        stack.push(a - b);
      } else if (op === 'mul') {
        stack.push(a * b);
      } else {
        stack.push(power(a, b));
      }
    }
  }
  code.mark(program.length - 1, 0, 'done');
  return stack.pop();
}

interface Input {
  expression: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Read');
  t.legend('path', 'Compiled');
  const powers = t.table('binding powers', ROWS, ['left', 'right']);
  for (let row = 0; row < ROWS.length; row++) {
    const [left, right] = POWERS[row];
    if (row === PREFIX) {
      powers.setText(row, LEFT, '-');
    } else {
      powers.set(row, LEFT, left);
    }
    if (row === CALL) {
      powers.setText(row, RIGHT, '-');
    } else {
      powers.set(row, RIGHT, right);
    }
  }
  const text = t.text('source', input.expression);
  const parser = new Parser(text, powers, t);
  const root = parser.parse();
  t.note('Compile the tree in post-order: operands first, then the operation that uses them');
  const code = t.table('bytecode', [], ['op', 'arg']);
  const program: Instruction[] = [];
  compileTree(root, parser, code, program);
  const result = execute(code, program, t);
  t.set('result', result);
}
