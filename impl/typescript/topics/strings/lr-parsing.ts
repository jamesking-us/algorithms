// LR parsing: build the SLR(1) table of a grammar from its LR(0) item sets, then parse by shifting
// tokens onto a stack and reducing the top of the stack by a rule whenever the table says so.
import type { TracedGrid, TracedNode, TracedText, Tracer } from '#algoviz';

/** A rule: its head (one capital letter) and its body. */
type Rule = [string, string];
/** An item: a rule and the position of the dot in its body. */
type Item = [number, number];

/** Capital letters are nonterminals; every other character is a terminal. */
function isNonterminal(symbol: string): boolean {
  return 'A' <= symbol && symbol <= 'Z';
}

function sameItems(a: Item[], b: Item[]): boolean {
  return a.length === b.length && a.every(([rule, dot], k) => rule === b[k][0] && dot === b[k][1]);
}

/**
 * The SLR(1) parsing table of a grammar.
 *
 * The grammar is given as rules (head, body) with a non-empty body; the head of the first is the
 * start symbol S. Rule 0, S' -> S, is added in front. An item (rule, dot) is a rule with a mark
 * in its body that says how much of it has been read; a state is a set of items.
 *
 * `action[state][terminal]` is "s7" (shift and go to state 7), "r3" (reduce by rule 3), "acc" or
 * "" (error); `goto[state][nonterminal]` is a state or -1. A cell that would need two different
 * actions is a conflict.
 */
export class Table {
  private readonly t: Tracer;
  readonly rules: Rule[];
  readonly terminals: string[] = [];
  readonly nonterminals: string[] = [];
  private readonly states: Item[][] = [];
  private readonly kernels: Item[][] = [];
  private readonly moves: [string, number][][] = []; // from each state: (symbol, state it leads to)
  readonly action: string[][] = [];
  readonly goto: number[][] = [];
  readonly conflicts: [number, string, string, string][] = []; // (state, terminal, one action, the other)
  private readonly follow: boolean[][];
  grid!: TracedGrid;

  constructor(rules: Rule[], t: Tracer) {
    this.t = t;
    const start = rules[0][0];
    this.rules = [[start + "'", start], ...rules];
    for (const [head, body] of rules) {
      if (head.length !== 1 || !isNonterminal(head)) {
        throw new Error('the head of a rule must be one capital letter');
      }
      if (body === '' || body.includes('$')) {
        throw new Error('the body of a rule must not be empty or contain $, which marks the end of the input');
      }
      if (!this.nonterminals.includes(head)) {
        this.nonterminals.push(head);
      }
    }
    for (const [, body] of rules) {
      for (const symbol of body) {
        if (!isNonterminal(symbol) && !this.terminals.includes(symbol)) {
          this.terminals.push(symbol);
        }
        if (isNonterminal(symbol) && !this.nonterminals.includes(symbol)) {
          throw new Error(`${symbol} has no rule`);
        }
      }
    }
    this.terminals.push('$'); // the end of the input
    this.buildStates();
    this.follow = this.followSets();
  }

  ruleText(rule: number): string {
    return `${this.rules[rule][0]} → ${this.rules[rule][1]}`;
  }

  itemText([rule, dot]: Item): string {
    const [head, body] = this.rules[rule];
    return `${head}→${body.slice(0, dot)}·${body.slice(dot)}`;
  }

  /** A dot before a nonterminal means one of its rules may start here: add each with the dot in front. */
  closure(kernel: Item[]): Item[] {
    const items: Item[] = [...kernel];
    let k = 0;
    while (k < items.length) {
      const [rule, dot] = items[k];
      k++;
      const body = this.rules[rule][1];
      if (dot < body.length && isNonterminal(body[dot])) {
        for (let r = 1; r < this.rules.length; r++) {
          if (this.rules[r][0] === body[dot] && !items.some(([ir, id]) => ir === r && id === 0)) {
            items.push([r, 0]);
          }
        }
      }
    }
    return items;
  }

  /** The LR(0) automaton: from each state, moving the dot over a symbol leads to another state. */
  private buildStates(): void {
    this.kernels.push([[0, 0]]);
    this.states.push(this.closure([[0, 0]]));
    let k = 0;
    while (k < this.states.length) {
      const items = this.states[k];
      const symbols: string[] = [];
      for (const [rule, dot] of items) {
        const body = this.rules[rule][1];
        if (dot < body.length && !symbols.includes(body[dot])) {
          symbols.push(body[dot]);
        }
      }
      const moves: [string, number][] = [];
      for (const symbol of symbols) {
        const kernel: Item[] = items
          .filter(([rule, dot]) => dot < this.rules[rule][1].length && this.rules[rule][1][dot] === symbol)
          .map(([rule, dot]): Item => [rule, dot + 1])
          .sort((a, b) => a[0] - b[0] || a[1] - b[1]);
        let index = this.kernels.findIndex((known) => sameItems(known, kernel));
        if (index === -1) {
          this.kernels.push(kernel);
          this.states.push(this.closure(kernel));
          index = this.kernels.length - 1;
        }
        moves.push([symbol, index]);
      }
      this.moves.push(moves);
      k++;
    }
  }

  /**
   * follow[A][a]: terminal a can come directly after nonterminal A in some sentence.
   *
   * No rule has an empty body, so what a symbol can start with is simple: a terminal starts with
   * itself, a nonterminal with whatever the first symbol of one of its rules starts with.
   */
  private followSets(): boolean[][] {
    const count = this.nonterminals.length;
    const width = this.terminals.length;
    const first = Array.from({ length: count }, () => new Array<boolean>(width).fill(false));
    let changed = true;
    while (changed) {
      changed = false;
      for (const [head, body] of this.rules.slice(1)) {
        const a = this.nonterminals.indexOf(head);
        for (let x = 0; x < width; x++) {
          const starts = isNonterminal(body[0])
            ? first[this.nonterminals.indexOf(body[0])][x]
            : body[0] === this.terminals[x];
          if (starts && !first[a][x]) {
            first[a][x] = true;
            changed = true;
          }
        }
      }
    }
    const follow = Array.from({ length: count }, () => new Array<boolean>(width).fill(false));
    follow[0][width - 1] = true; // the end of the input can follow the start symbol
    changed = true;
    while (changed) {
      changed = false;
      for (const [head, body] of this.rules.slice(1)) {
        const a = this.nonterminals.indexOf(head);
        for (let k = 0; k < body.length; k++) {
          if (!isNonterminal(body[k])) {
            continue;
          }
          const b = this.nonterminals.indexOf(body[k]);
          for (let x = 0; x < width; x++) {
            let after: boolean;
            if (k + 1 === body.length) {
              after = follow[a][x];
            } else if (isNonterminal(body[k + 1])) {
              after = first[this.nonterminals.indexOf(body[k + 1])][x];
            } else {
              after = body[k + 1] === this.terminals[x];
            }
            if (after && !follow[b][x]) {
              follow[b][x] = true;
              changed = true;
            }
          }
        }
      }
    }
    return follow;
  }

  /** Write the table. A move over a terminal is a shift, a move over a nonterminal a goto, and
   * an item with the dot at its end a reduction on every terminal that can follow its head.
   * Returns the number of conflicts. */
  fill(): number {
    const rows = this.kernels.map((kernel, k) => `${k}: ` + kernel.map((item) => this.itemText(item)).join('  '));
    this.grid = this.t.table('table', rows, [...this.terminals, ...this.nonterminals]);
    for (let k = 0; k < this.states.length; k++) {
      this.action.push(new Array<string>(this.terminals.length).fill(''));
      this.goto.push(new Array<number>(this.nonterminals.length).fill(-1));
      for (const [symbol, target] of this.moves[k]) {
        if (isNonterminal(symbol)) {
          const column = this.nonterminals.indexOf(symbol);
          this.goto[k][column] = target;
          this.grid.set(k, this.terminals.length + column, target);
        } else {
          this.put(k, this.terminals.indexOf(symbol), `s${target}`);
        }
      }
      for (const [rule, dot] of this.states[k]) {
        if (dot < this.rules[rule][1].length) {
          continue;
        }
        if (rule === 0) {
          this.put(k, this.terminals.length - 1, 'acc');
          continue;
        }
        const a = this.nonterminals.indexOf(this.rules[rule][0]);
        for (let x = 0; x < this.terminals.length; x++) {
          if (this.follow[a][x]) {
            this.put(k, x, `r${rule}`);
          }
        }
      }
    }
    return this.conflicts.length;
  }

  /** Enter an action. A cell that already holds another one is a conflict; the first stays. */
  private put(state: number, column: number, action: string): void {
    const existing = this.action[state][column];
    if (existing === '') {
      this.action[state][column] = action;
      this.grid.setText(state, column, action);
      return;
    }
    this.conflicts.push([state, this.terminals[column], existing, action]);
    this.grid.setText(state, column, `${existing[0]}/${action[0]}`);
    this.grid.mark(state, column, 'target');
    let both: string;
    if (existing === 'acc') {
      both = 'accept';
    } else if (existing[0] === 's') {
      both = 'shift';
    } else {
      both = `reduce by ${this.ruleText(Number(existing.slice(1)))}`;
    }
    this.t.note(
      `Conflict in state ${state} on ${this.terminals[column]}: ${both}, or reduce by ` +
        `${this.ruleText(Number(action.slice(1)))}? One lookahead token cannot decide`,
    );
  }
}

/** A node of the parse tree: a symbol and, for a nonterminal, the nodes of the rule's body. */
interface Tree {
  symbol: string;
  kids: Tree[];
  view: TracedNode;
}

/** A shift-reduce parser driven by a table without conflicts. */
export class Parser {
  private readonly table: Table;
  private readonly words: TracedText; // the input with the end marker $ after it
  private readonly t: Tracer;
  errorAt = -1;
  root: Tree | null = null;

  constructor(table: Table, words: TracedText, t: Tracer) {
    this.table = table;
    this.words = words;
    this.t = t;
  }

  /** The state on top of the stack and the next token select an action, until the table says
   * accept or has no entry. Returns whether the input is a sentence of the grammar. */
  parse(): boolean {
    const { table, words, t } = this;
    const states = t.stack('states');
    const symbols = t.symbolStack('symbols');
    const nodes = t.nodes('parse tree', 'tree');
    const forest: Tree[] = []; // the tree of each symbol on the stack
    states.push(0);
    let position = 0;
    while (true) {
      words.pointer('next', position);
      const token = words.peek(position);
      const state = states.top();
      let column = table.terminals.indexOf(token);
      let action = '';
      if (column !== -1) {
        table.grid.get(state, column);
        action = table.action[state][column];
      }
      if (action === 'acc') {
        this.root = forest[forest.length - 1];
        this.root.view.mark('done');
        t.note('The whole input has been reduced to the start symbol: accepted');
        return true;
      }
      if (action === '') {
        this.errorAt = position;
        words.mark(position, 'target');
        const expected = table.terminals.filter((_, x) => table.action[state][x] !== '');
        const found = position === words.size() - 1 ? 'the end of the input' : `'${token}'`;
        t.note(`Syntax error at position ${position + 1}: found ${found}, expected ${expected.join(' or ')}`);
        return false;
      }
      if (action[0] === 's') {
        symbols.push(token);
        states.push(Number(action.slice(1)));
        forest.push({ symbol: token, kids: [], view: nodes.create(0, token) });
        words.mark(position, 'done');
        position++;
        continue;
      }
      const rule = Number(action.slice(1));
      const [head, body] = table.rules[rule];
      t.set('reduce', table.ruleText(rule));
      const kids = forest.slice(forest.length - body.length);
      for (let k = 0; k < body.length; k++) {
        symbols.pop();
        states.pop();
        forest.pop();
      }
      const parent: Tree = { symbol: head, kids, view: nodes.create(0, head) };
      for (let k = 0; k < body.length; k++) {
        parent.view.setChild(String(k), kids[k].view);
      }
      const exposed = states.top();
      column = table.nonterminals.indexOf(head);
      table.grid.get(exposed, table.terminals.length + column);
      symbols.push(head);
      states.push(table.goto[exposed][column]);
      forest.push(parent);
    }
  }
}

export function run(input: { rules: string[][]; input: string }, t: Tracer): void {
  t.legend('target', 'Conflict or syntax error');
  t.legend('done', 'Read');
  const rules = input.rules.map((rule): Rule => [rule[0], rule[1]]);
  if (rules.length === 0) {
    throw new Error('a grammar needs at least one rule');
  }
  if (input.input.includes('$')) {
    throw new Error('$ marks the end of the input and cannot be part of it');
  }
  const words = t.text('input', input.input + '$');
  const table = new Table(rules, t);
  for (let rule = 1; rule < table.rules.length; rule++) {
    t.set(`rule ${rule}`, table.ruleText(rule));
  }
  const conflicts = table.fill();
  if (conflicts > 0) {
    t.note(
      `${conflicts} conflict${conflicts === 1 ? '' : 's'}: a cell of the table would need two actions, ` +
        'so the grammar is not SLR(1) and no parser can be built from it',
    );
    t.set('accepted', 'no parser');
    return;
  }
  const parser = new Parser(table, words, t);
  const accepted = parser.parse();
  t.set('accepted', accepted ? 'yes' : 'no');
}
