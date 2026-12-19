// Earley parsing: decide whether a context-free grammar derives a string, filling one chart column of dotted rules per position.
import type { TracedGrid, TracedStack, TracedText, Tracer } from '#algoviz';

/** Capital letters are nonterminals; every other character is a terminal. */
function isNonterminal(symbol: string): boolean {
  return 'A' <= symbol && symbol <= 'Z';
}

/** An item: a rule, the position of the dot in its body, and its origin. */
type Item = [number, number, number];

/**
 * A grammar given as rules (head, body), where the head is a capital letter and the body a
 * non-empty string of symbols. The head of the first rule is the start symbol.
 *
 * An item is a rule with a dot in its body, saying how much of the body has been read, and an
 * origin, the position where reading the rule began. Column k of the chart holds the items that
 * are possible after reading the first k characters. The table has one row for each dotted rule
 * and one column for each position; a cell lists the origins of the items it holds.
 */
class Parser {
  private readonly rules: [string, string][];
  private readonly words: TracedText;
  private readonly t: Tracer;
  private readonly n: number;
  private readonly firstRow: number[] = []; // the row of each rule with the dot at the start
  private readonly labels: string[];
  private readonly chart: TracedGrid;
  private readonly agenda: TracedStack<string>;
  private readonly pending: Item[] = []; // the agenda's items as (rule, dot, origin)
  private readonly columns: Item[][]; // items in the order added
  private readonly origins: number[][][]; // by row, then column

  constructor(rules: [string, string][], words: TracedText, t: Tracer) {
    this.rules = rules;
    this.words = words;
    this.t = t;
    this.n = words.size();
    const labels: string[] = [];
    for (const [head, body] of rules) {
      this.firstRow.push(labels.length);
      for (let dot = 0; dot <= body.length; dot++) {
        labels.push(`${head}→${body.slice(0, dot)}·${body.slice(dot)}`);
      }
    }
    this.labels = labels;
    this.chart = t.table('chart', labels, Array.from({ length: this.n + 1 }, (_, k) => String(k)));
    this.agenda = t.symbolStack('agenda');
    this.columns = Array.from({ length: this.n + 1 }, () => []);
    this.origins = labels.map(() => Array.from({ length: this.n + 1 }, () => []));
  }

  private row(rule: number, dot: number): number {
    return this.firstRow[rule] + dot;
  }

  private name(rule: number, dot: number, origin: number): string {
    return `(${this.labels[this.row(rule, dot)]}, ${origin})`;
  }

  /** Put an item into a column of the chart, unless it is there already. */
  private add(rule: number, dot: number, origin: number, column: number, current: number): void {
    const row = this.row(rule, dot);
    if (this.origins[row][column].includes(origin)) {
      return;
    }
    this.origins[row][column].push(origin);
    this.columns[column].push([rule, dot, origin]);
    const sorted = [...this.origins[row][column]].sort((a, b) => a - b);
    this.chart.setText(row, column, sorted.map((o) => String(o)).join(','));
    if (column === current) {
      this.agenda.push(this.name(rule, dot, origin));
      this.pending.push([rule, dot, origin]);
    }
  }

  parse(): boolean {
    const start = this.rules[0][0];
    for (let r = 0; r < this.rules.length; r++) {
      if (this.rules[r][0] === start) {
        this.add(r, 0, 0, 0, 0);
      }
    }
    for (let k = 0; k <= this.n; k++) {
      if (k > 0) {
        this.words.pointer('k', k);
        for (const [rule, dot, origin] of this.columns[k]) { // the items the scans put here wait their turn
          this.agenda.push(this.name(rule, dot, origin));
          this.pending.push([rule, dot, origin]);
        }
      }
      while (!this.agenda.empty()) {
        this.agenda.pop();
        const [rule, dot, origin] = this.pending.pop()!;
        const row = this.row(rule, dot);
        this.chart.mark(row, k, 'active');
        const body = this.rules[rule][1];
        if (dot === body.length) {
          this.complete(rule, origin, k);
        } else if (isNonterminal(body[dot])) {
          this.predict(body[dot], k);
        } else if (k < this.n) {
          this.scan(rule, dot, origin, k);
        }
        this.chart.mark(row, k, 'visited');
      }
      if (k < this.n) {
        if (this.columns[k + 1].length === 0) {
          this.words.mark(k, 'rejected');
          this.t.note(`No item in column ${k} can read '${this.words.peek(k)}': the input is rejected there`);
          return false;
        }
        this.words.mark(k, 'done');
      }
    }
    return this.accept(start);
  }

  /** The dot is before a nonterminal: every rule for it may begin here. */
  private predict(symbol: string, k: number): void {
    for (let r = 0; r < this.rules.length; r++) {
      if (this.rules[r][0] === symbol) {
        this.add(r, 0, k, k, k);
      }
    }
  }

  /** The dot is before a terminal: if the next character is that terminal, step over it into the next column. */
  private scan(rule: number, dot: number, origin: number, k: number): void {
    if (this.words.get(k) === this.rules[rule][1][dot]) {
      this.add(rule, dot + 1, origin, k + 1, k);
    }
  }

  /** A rule was read in full from `origin` to k: every item at `origin` waiting for its head steps over it. */
  private complete(rule: number, origin: number, k: number): void {
    const head = this.rules[rule][0];
    for (const [waiting, dot, start] of [...this.columns[origin]]) {
      const body = this.rules[waiting][1];
      if (dot < body.length && body[dot] === head) {
        this.chart.get(this.row(waiting, dot), origin);
        this.add(waiting, dot + 1, start, k, k);
      }
    }
  }

  /** Accepted if the last column holds a rule for the start symbol read in full from position 0. */
  private accept(start: string): boolean {
    let accepted = false;
    for (let r = 0; r < this.rules.length; r++) {
      const row = this.row(r, this.rules[r][1].length);
      if (this.rules[r][0] === start && this.origins[row][this.n].includes(0)) {
        this.chart.mark(row, this.n, 'path');
        accepted = true;
      }
    }
    if (accepted) {
      this.t.note(`Column ${this.n} holds a rule for ${start} read in full from position 0: the input is accepted`);
    } else {
      this.t.note(`Column ${this.n} holds no rule for ${start} read in full from position 0: the input is rejected`);
    }
    return accepted;
  }
}

interface Input {
  rules: string[][];
  input: string;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Being processed');
  t.legend('visited', 'Processed');
  t.legend('path', 'Accepting item');
  const rules: [string, string][] = input.rules.map((rule) => [rule[0], rule[1]]);
  const words = t.text('input', input.input);
  const parser = new Parser(rules, words, t);
  const accepted = parser.parse();
  t.set('accepted', accepted ? 'yes' : 'no');
}
