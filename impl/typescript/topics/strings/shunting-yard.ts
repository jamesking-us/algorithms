// Shunting-yard: turn an infix expression into postfix with a stack of operators, then evaluate the postfix with a stack of values.
import type { TracedNode, TracedNodes, TracedText, Tracer } from '#algoviz';

// How tightly each operator binds. "(" binds least of all, so nothing is ever popped past it.
const PRECEDENCE = new Map<string, number>([['(', 0], ['+', 1], ['-', 1], ['*', 2], ['^', 3]]);
const RIGHT_ASSOCIATIVE = '^'; // 2^3^2 is 2^(3^2); the others group to the left: 8-3-2 is (8-3)-2

function isDigit(ch: string): boolean {
  return '0' <= ch && ch <= '9';
}

/** A linked stack of operators. Each node shows its operator and holds its precedence. */
class OperatorStack {
  private readonly nodes: TracedNodes;
  private top: TracedNode | null = null;
  private readonly symbols: string[] = []; // the operators from bottom to top, untraced
  private readonly positions: number[] = []; // and where each stands in the expression

  constructor(t: Tracer) {
    this.nodes = t.nodes('operators', 'list');
  }

  empty(): boolean {
    return this.top === null;
  }

  push(symbol: string, position: number): void {
    const node = this.nodes.create(PRECEDENCE.get(symbol)!, symbol);
    if (this.top !== null) {
      node.next = this.top;
    }
    this.top = node;
    this.nodes.pointer('top', node);
    this.symbols.push(symbol);
    this.positions.push(position);
  }

  /** Take the top operator off: its symbol and where it stands in the expression. */
  pop(): [string, number] {
    const node = this.top!;
    this.top = node.next;
    this.nodes.pointer('top', this.top);
    this.nodes.free(node);
    return [this.symbols.pop()!, this.positions.pop()!];
  }

  topPrecedence(): number {
    return this.top!.value;
  }
}

/**
 * Read the infix expression once, left to right. Numbers go straight to the output; operators wait on the stack.
 *
 * An operator waits until one that binds less tightly arrives, so everything popped before
 * it binds at least as tightly and belongs in the output first.
 */
function toPostfix(expression: TracedText, t: Tracer): TracedText {
  const output = t.text('output', '');
  output.align(expression, 0);
  const operators = new OperatorStack(t);

  const popToOutput = (): void => {
    const [symbol, position] = operators.pop();
    output.append(symbol);
    expression.mark(position, 'done');
  };

  for (let i = 0; i < expression.size(); i++) {
    expression.pointer('i', i);
    const token = expression.get(i);
    if (isDigit(token)) {
      output.append(token);
      expression.mark(i, 'done');
    } else if (token === '(') {
      operators.push(token, i);
      expression.mark(i, 'frontier');
    } else if (token === ')') {
      while (operators.topPrecedence() !== PRECEDENCE.get('(')) {
        popToOutput();
      }
      const [, opening] = operators.pop(); // parentheses never reach the output
      expression.mark(opening, 'rejected');
      expression.mark(i, 'rejected');
    } else {
      const mine = PRECEDENCE.get(token)!;
      while (!operators.empty()) {
        const above = operators.topPrecedence();
        if (above < mine || (above === mine && token === RIGHT_ASSOCIATIVE)) {
          break;
        }
        popToOutput();
      }
      operators.push(token, i);
      expression.mark(i, 'frontier');
    }
  }
  expression.pointer('i', -1);
  while (!operators.empty()) {
    popToOutput();
  }
  return output;
}

function apply(operator: string, a: number, b: number): number {
  if (operator === '+') {
    return a + b;
  }
  if (operator === '-') {
    return a - b;
  }
  if (operator === '*') {
    return a * b;
  }
  let power = 1; // "^": b is never negative
  for (let k = 0; k < b; k++) {
    power *= a;
  }
  return power;
}

/** Evaluate postfix with a stack of values: a number is pushed; an operator pops two and pushes the result. */
function evaluate(postfix: TracedText, t: Tracer): number {
  const values = t.stack('values');
  for (let i = 0; i < postfix.size(); i++) {
    postfix.pointer('i', i);
    const token = postfix.get(i);
    if (isDigit(token)) {
      values.push(token.charCodeAt(0) - '0'.charCodeAt(0));
    } else {
      const b = values.pop(); // the right operand is on top
      const a = values.pop();
      values.push(apply(token, a, b));
    }
  }
  postfix.pointer('i', -1);
  return values.pop();
}

interface Input {
  expression: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'On the stack');
  t.legend('done', 'In the output');
  t.legend('rejected', 'Dropped');
  const expression = t.text('expression', input.expression);
  t.note('Precedence: ^ binds tightest, then *, then + and -. Equal operators group to the left, except ^');
  const postfix = toPostfix(expression, t);
  t.note('The postfix needs no parentheses and no precedence: evaluate it left to right with a stack of values');
  const result = evaluate(postfix, t);
  t.set('result', result);
}
