// Type inference by unification: give every part of an expression a type variable, write down the
// equations the expression's shape demands between them, and solve the equations one at a time by
// building up a substitution.
import type { TracedGrid, TracedNode, TracedNodes, Tracer } from '#algoviz';

/** A type: a variable t0, t1, ..., a base type (int or bool), or a function type left -> right. */
class Type {
  kind: string; // "var", "base" or "fun"
  number: number;
  name: string;
  left: Type | null;
  right: Type | null;

  constructor(kind: string, number: number = 0, name: string = '', left: Type | null = null,
    right: Type | null = null) {
    this.kind = kind;
    this.number = number;
    this.name = name;
    this.left = left;
    this.right = right;
  }
}

const INT = new Type('base', 0, 'int');
const BOOL = new Type('base', 0, 'bool');

function fn(left: Type, right: Type): Type {
  return new Type('fun', 0, '', left, right);
}

/** A type as text; a function type on the left of an arrow gets brackets. */
function show(ty: Type): string {
  if (ty.kind === 'var') {
    return `t${ty.number}`;
  }
  if (ty.kind === 'base') {
    return ty.name;
  }
  let left = show(ty.left!);
  if (ty.left!.kind === 'fun') {
    left = `(${left})`;
  }
  return `${left} -> ${show(ty.right!)}`;
}

type Expression = (string | number | Expression)[];

/** The equations collected from an expression and the substitution that solves them so far. */
class Inference {
  t: Tracer;
  variables = 0;
  left: Type[] = []; // equation k says left[k] = right[k]
  right: Type[] = [];
  origin: TracedNode[] = []; // the part of the expression each equation came from
  binding: (Type | null)[] = []; // binding[v] is what variable v stands for, once known
  nodes: TracedNode[] = []; // every part of the expression, in the order they were met
  nodeLabel: string[] = [];
  nodeType: Type[] = [];
  tree: TracedNodes;
  equations: TracedGrid;
  substitution: TracedGrid;

  constructor(t: Tracer) {
    this.t = t;
    this.tree = t.nodes('expression', 'tree');
    this.equations = t.table('equations', [], ['number']);
    this.substitution = t.table('substitution', [], ['from equation']);
  }

  /** A type variable not used before. */
  fresh(): Type {
    this.variables += 1;
    this.binding.push(null);
    return new Type('var', this.variables - 1);
  }

  /** Add the equation left = right to the list. */
  require(left: Type, right: Type, origin: TracedNode): void {
    this.left.push(left);
    this.right.push(right);
    this.origin.push(origin);
    const row = this.equations.addRow(`${show(left)} = ${show(right)}`);
    this.equations.set(row, 0, row + 1);
  }

  /** A node of the expression tree and the type variable that stands for its type. */
  node(label: string): [TracedNode, Type] {
    const view = this.tree.create(0, label);
    const ty = this.fresh();
    view.note(show(ty));
    this.nodes.push(view);
    this.nodeLabel.push(label);
    this.nodeType.push(ty);
    return [view, ty];
  }

  /** Walk the expression, giving each part a type variable and writing down what its shape demands.
   * `names` and `types` are the variables in scope, innermost last. Returns the part's node and type. */
  generate(expression: Expression, names: string[], types: Type[]): [TracedNode, Type] {
    const kind = expression[0] as string;
    let view: TracedNode;
    let ty: Type;
    if (kind === 'int') {
      [view, ty] = this.node(String(expression[1]));
      this.require(ty, INT, view);
    } else if (kind === 'true' || kind === 'false') {
      [view, ty] = this.node(kind);
      this.require(ty, BOOL, view);
    } else if (kind === 'var') {
      const name = expression[1] as string;
      [view, ty] = this.node(name);
      let position = names.length - 1;
      while (position >= 0 && names[position] !== name) {
        position -= 1;
      }
      if (position < 0) {
        throw new Error(`${name} is not defined`);
      }
      this.require(ty, types[position], view);
    } else if (kind === 'fun') { // fun x. body
      [view, ty] = this.node(`fun ${expression[1] as string}`);
      const parameter = this.fresh();
      names.push(expression[1] as string);
      types.push(parameter);
      const [bodyView, body] = this.generate(expression[2] as Expression, names, types);
      names.pop();
      types.pop();
      view.setChild('0', bodyView);
      this.require(ty, fn(parameter, body), view);
    } else if (kind === 'app') { // f x
      [view, ty] = this.node('apply');
      const [calleeView, callee] = this.generate(expression[1] as Expression, names, types);
      view.setChild('0', calleeView);
      const [argumentView, argument] = this.generate(expression[2] as Expression, names, types);
      view.setChild('1', argumentView);
      this.require(callee, fn(argument, ty), view);
    } else if (kind === 'add') { // a + b
      [view, ty] = this.node('+');
      const [firstView, first] = this.generate(expression[1] as Expression, names, types);
      view.setChild('0', firstView);
      const [secondView, second] = this.generate(expression[2] as Expression, names, types);
      view.setChild('1', secondView);
      this.require(first, INT, view);
      this.require(second, INT, view);
      this.require(ty, INT, view);
    } else if (kind === 'if') { // if c then a else b
      [view, ty] = this.node('if');
      const [conditionView, condition] = this.generate(expression[1] as Expression, names, types);
      view.setChild('0', conditionView);
      const [thenView, then] = this.generate(expression[2] as Expression, names, types);
      view.setChild('1', thenView);
      const [elseView, otherwise] = this.generate(expression[3] as Expression, names, types);
      view.setChild('2', elseView);
      this.require(condition, BOOL, view);
      this.require(then, otherwise, view);
      this.require(ty, then, view);
    } else {
      throw new Error(`unknown kind of expression: ${kind}`);
    }
    return [view, ty];
  }

  /** Follow the substitution from a variable to what it stands for, as far as it is known. */
  resolve(ty: Type): Type {
    while (ty.kind === 'var' && this.binding[ty.number] !== null) {
      ty = this.binding[ty.number]!;
    }
    return ty;
  }

  /** Whether a variable appears anywhere inside a type, once the substitution is applied. */
  occurs(variable: number, ty: Type): boolean {
    ty = this.resolve(ty);
    if (ty.kind === 'var') {
      return ty.number === variable;
    }
    if (ty.kind === 'fun') {
      return this.occurs(variable, ty.left!) || this.occurs(variable, ty.right!);
    }
    return false;
  }

  /** A type with every solved variable replaced by what it stands for, all the way down. */
  apply(ty: Type): Type {
    ty = this.resolve(ty);
    if (ty.kind === 'fun') {
      return fn(this.apply(ty.left!), this.apply(ty.right!));
    }
    return ty;
  }

  /** Extend the substitution: from now on the variable stands for the type. */
  bind(variable: number, ty: Type, equation: number): void {
    this.binding[variable] = ty;
    const row = this.substitution.addRow(`t${variable} := ${show(ty)}`);
    this.substitution.set(row, 0, equation + 1);
  }

  /** Unify the two sides of each equation in turn; equations between function types add two more.
   * Returns "" when every equation holds, or a description of the first one that cannot. */
  solve(): string {
    let k = 0;
    while (k < this.left.length) {
      this.equations.mark(k, 0, 'active');
      const left = this.resolve(this.left[k]);
      const right = this.resolve(this.right[k]);
      this.t.set('unify', `${show(left)} with ${show(right)}`);
      let problem = '';
      if (left.kind === 'var' && right.kind === 'var' && left.number === right.number) {
        // the two sides are already the same variable
      } else if (left.kind === 'var') {
        if (this.occurs(left.number, right)) {
          problem = `t${left.number} = ${show(this.apply(right))} would make t${left.number} contain itself`;
        } else {
          this.bind(left.number, right, k);
        }
      } else if (right.kind === 'var') {
        if (this.occurs(right.number, left)) {
          problem = `t${right.number} = ${show(this.apply(left))} would make t${right.number} contain itself`;
        } else {
          this.bind(right.number, left, k);
        }
      } else if (left.kind === 'fun' && right.kind === 'fun') {
        this.require(left.left!, right.left!, this.origin[k]);
        this.require(left.right!, right.right!, this.origin[k]);
      } else if (left.kind !== right.kind || left.name !== right.name) {
        problem = `${show(left)} cannot equal ${show(right)}`;
      }
      if (problem !== '') {
        this.equations.mark(k, 0, 'rejected');
        this.origin[k].mark('rejected');
        return `equation ${k + 1} cannot hold: ${problem}`;
      }
      this.equations.mark(k, 0, 'visited');
      k += 1;
    }
    this.t.set('unify', null);
    return '';
  }
}

export function run(input: { text: string; expression: Expression }, t: Tracer): void {
  t.legend('rejected', 'Cannot hold');
  t.legend('visited', 'Solved');
  t.legend('done', 'Typed');
  t.note(`Expression: ${input.text}`);
  const inference = new Inference(t);
  const [, whole] = inference.generate(input.expression, [], []);
  const problem = inference.solve();
  if (problem !== '') {
    t.note(`Type error, ${problem}`);
    return;
  }
  for (let k = 0; k < inference.nodes.length; k++) {
    inference.nodes[k].mark('done');
    const variable = show(inference.nodeType[k]);
    t.note(`${variable} = ${show(inference.apply(inference.nodeType[k]))}, the type of ${inference.nodeLabel[k]}`);
  }
  t.note(`The expression has type ${show(inference.apply(whole))}`);
}
