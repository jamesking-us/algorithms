// Datalog evaluation: derive everything that follows from facts and rules, bottom-up. Naive evaluation
// applies every rule to all facts each round; semi-naive evaluation only joins with the facts that are new.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/** relation(term, ...). A term is the number of a constant, or -1 - v for variable number v. */
class Atom {
  relation: number;
  terms: number[];

  constructor(relation: number, terms: number[]) {
    this.relation = relation;
    this.terms = terms;
  }
}

/** head :- body. Every variable of the head also appears in the body. */
class Rule {
  head: Atom;
  body: Atom[];
  variables: number;

  constructor(head: Atom, body: Atom[], variables: number) {
    this.head = head;
    this.body = body;
    this.variables = variables;
  }
}

function contains(facts: number[][], fact: number[]): boolean {
  return facts.some((f) => f.length === fact.length && f.every((x, i) => x === fact[i]));
}

interface Input {
  functions: GraphSpec;
  edge_relation: string;
  facts: string[][];
  rules: { head: string[]; body: string[][] }[];
  query: string[];
  methods: string[];
}

/** Facts and rules about the functions of a call graph.
 *
 * Constants are the nodes of the graph and an edge u -> v is the fact edge_relation(u, v).
 * `facts[r]` lists the tuples of relation r in the order they were added; a relation is derived
 * if it is the head of some rule. Derived relations with two columns are shown as tables, those
 * with one column as marks on the nodes. */
class Engine {
  graph: TracedGraph;
  t: Tracer;
  n: number;
  relations: string[] = [];
  arity: number[] = [];
  base: number[][][] = []; // the facts given, by relation
  edgeRelation: number;
  rules: Rule[] = [];
  ruleText: string[] = [];
  queryNames: string[] = []; // the variables of the query
  query: Atom;
  derived: boolean[];
  tables: (TracedGrid | null)[];
  facts: number[][][] = [];
  firings: TracedGrid;
  roundsShown = 0;

  constructor(graph: TracedGraph, input: Input, t: Tracer) {
    this.graph = graph;
    this.t = t;
    this.n = graph.size();
    this.edgeRelation = this.relation(input.edge_relation, 2);
    for (const { u, v } of graph.edges()) {
      if (!contains(this.base[this.edgeRelation], [u, v])) {
        this.base[this.edgeRelation].push([u, v]);
      }
    }
    for (const fact of input.facts) {
      const r = this.relation(fact[0], fact.length - 1);
      const constants = fact.slice(1).map((name) => this.constant(name));
      if (!contains(this.base[r], constants)) { // a relation is a set: a fact given twice counts once
        this.base[r].push(constants);
      }
    }
    for (const spec of input.rules) {
      const names: string[] = [];
      const body = spec.body.map((part) => this.atom(part, names));
      const bound = names.length;
      const head = this.atom(spec.head, names);
      if (names.length > bound) {
        throw new Error('a variable of the head must appear in the body');
      }
      this.rules.push(new Rule(head, body, names.length));
      this.ruleText.push(`${this.text(spec.head)} :- ${spec.body.map((part) => this.text(part)).join(', ')}`);
    }
    this.query = this.atom(input.query, this.queryNames);
    this.derived = new Array<boolean>(this.relations.length).fill(false);
    for (const rule of this.rules) {
      this.derived[rule.head.relation] = true;
    }
    const labels: string[] = [];
    for (let u = 0; u < this.n; u++) {
      labels.push(graph.label(u));
    }
    this.tables = new Array<TracedGrid | null>(this.relations.length).fill(null);
    for (let r = 0; r < this.relations.length; r++) {
      if (this.derived[r] && this.arity[r] === 2) {
        this.tables[r] = t.table(this.relations[r], labels, labels);
      }
      if (!this.derived[r] && this.arity[r] === 1) {
        for (const fact of this.base[r]) {
          graph.markNode(fact[0], 'target');
        }
      }
    }
    this.firings = t.table('rule firings', [], input.methods);
  }

  relation(name: string, arity: number): number {
    if (!this.relations.includes(name)) {
      this.relations.push(name);
      this.arity.push(arity);
      this.base.push([]);
    }
    const r = this.relations.indexOf(name);
    if (this.arity[r] !== arity) {
      throw new Error(`${name} is used with ${arity} and with ${this.arity[r]} terms`);
    }
    return r;
  }

  constant(name: string): number {
    for (let u = 0; u < this.n; u++) {
      if (this.graph.label(u) === name) {
        return u;
      }
    }
    throw new Error(`${name} is not a function of the graph`);
  }

  /** An atom from ["reaches", "X", "wipe"]: a term that starts with a capital is a variable. */
  atom(source: string[], names: string[]): Atom {
    const terms: number[] = [];
    for (const term of source.slice(1)) {
      if (term[0] >= 'A' && term[0] <= 'Z') {
        if (!names.includes(term)) {
          names.push(term);
        }
        terms.push(-1 - names.indexOf(term));
      } else {
        terms.push(this.constant(term));
      }
    }
    return new Atom(this.relation(source[0], source.length - 1), terms);
  }

  text(source: string[]): string {
    return `${source[0]}(${source.slice(1).join(', ')})`;
  }

  /** Every way to satisfy the body of a rule, as the values of its variables. Body atom k may
   * only use the facts of its relation numbered ranges[k][0] up to ranges[k][1]. */
  matches(rule: Rule, ranges: [number, number][]): number[][] {
    let partial: number[][] = [new Array<number>(rule.variables).fill(-1)];
    for (let k = 0; k < rule.body.length; k++) {
      const atom = rule.body[k];
      const extended: number[][] = [];
      for (const binding of partial) {
        for (let index = ranges[k][0]; index < ranges[k][1]; index++) {
          const fact = this.facts[atom.relation][index];
          const values = [...binding];
          let fits = true;
          for (let position = 0; position < fact.length; position++) {
            const term = atom.terms[position];
            if (term >= 0) {
              fits = term === fact[position];
            } else if (values[-1 - term] === -1) {
              values[-1 - term] = fact[position];
            } else {
              fits = values[-1 - term] === fact[position];
            }
            if (!fits) {
              break;
            }
          }
          if (fits) {
            extended.push(values);
          }
        }
      }
      partial = extended;
    }
    return partial;
  }

  /** One firing: the body is satisfied, so the head follows. It is new only if it is neither a
   * known fact nor already derived in this round. */
  fire(rule: Rule, values: number[], round: number, fresh: number[][][], again: boolean): void {
    for (const atom of rule.body) {
      if (atom.relation === this.edgeRelation) {
        const [u, v] = atom.terms.map((term) => (term >= 0 ? term : values[-1 - term]));
        this.graph.inspect(u, v);
        break;
      }
    }
    const r = rule.head.relation;
    const fact = rule.head.terms.map((term) => (term >= 0 ? term : values[-1 - term]));
    const table = this.tables[r];
    if (contains(this.facts[r], fact) || contains(fresh[r], fact)) {
      if (table !== null) {
        table.get(fact[0], fact[1]); // derived before: this firing was wasted work
      }
      return;
    }
    fresh[r].push(fact);
    if (table !== null) {
      if (again) {
        table.mark(fact[0], fact[1], 'done');
      } else {
        table.set(fact[0], fact[1], round);
      }
    } else if (this.arity[r] === 1) {
      this.graph.markNode(fact[0], 'frontier');
    }
  }

  /** Write the number of firings of a round into the table of counts. */
  record(round: number, column: number, count: number): void {
    if (round > this.roundsShown) {
      this.firings.addRow(`round ${round}`);
      this.roundsShown = round;
    }
    this.firings.set(round - 1, column, count);
  }

  /** Apply the rules round after round until a round derives nothing new. Returns the number
   * of rule firings.
   *
   * Naive: every body atom ranges over all facts known at the start of the round. Semi-naive:
   * a rule is run once for each body atom, with that atom restricted to the facts derived in
   * the round before, the atoms before it over all facts and the atoms after it over the older
   * facts only, so that no combination of facts is ever joined twice. */
  evaluate(semiNaive: boolean, column: number): number {
    this.facts = this.base.map((facts) => [...facts]);
    const old = new Array<number>(this.relations.length).fill(0); // facts numbered below old[r] were known before the last round
    let total = 0;
    let round = 0;
    while (true) {
      round += 1;
      this.t.set('round', round);
      const known = this.facts.map((facts) => facts.length);
      const fresh: number[][][] = this.relations.map(() => []);
      let count = 0;
      for (const rule of this.rules) {
        if (!semiNaive) {
          const ranges: [number, number][] = rule.body.map((atom) => [0, known[atom.relation]]);
          for (const values of this.matches(rule, ranges)) {
            count += 1;
            this.fire(rule, values, round, fresh, column > 0);
          }
          continue;
        }
        for (let fresher = 0; fresher < rule.body.length; fresher++) {
          const ranges: [number, number][] = [];
          for (let k = 0; k < rule.body.length; k++) {
            const r = rule.body[k].relation;
            if (k < fresher) {
              ranges.push([0, known[r]]);
            } else if (k === fresher) {
              ranges.push([old[r], known[r]]);
            } else {
              ranges.push([0, old[r]]);
            }
          }
          for (const values of this.matches(rule, ranges)) {
            count += 1;
            this.fire(rule, values, round, fresh, column > 0);
          }
        }
      }
      this.record(round, column, count);
      total += count;
      let added = 0;
      for (let r = 0; r < this.relations.length; r++) {
        old[r] = known[r];
        this.facts[r].push(...fresh[r]);
        added += fresh[r].length;
      }
      if (added === 0) {
        break;
      }
    }
    this.t.set('round', null);
    return total;
  }

  /** The facts that fit the query, as the values of its variables. */
  answer(): string[] {
    const atom = this.query;
    const answers: string[] = [];
    for (const fact of this.facts[atom.relation]) {
      const values = new Array<number>(this.queryNames.length).fill(-1);
      let fits = true;
      for (let position = 0; position < fact.length; position++) {
        const term = atom.terms[position];
        if (term >= 0) {
          fits = fits && term === fact[position];
        } else if (values[-1 - term] === -1) {
          values[-1 - term] = fact[position];
        } else {
          fits = fits && values[-1 - term] === fact[position];
        }
      }
      if (!fits) {
        continue;
      }
      const table = this.tables[atom.relation];
      if (table !== null) {
        table.mark(fact[0], fact[1], 'path');
      }
      if (values.length > 0) {
        this.graph.markNode(values[0], 'path');
      }
      answers.push(values.map((value) => this.graph.label(value)).join(' '));
    }
    return answers;
  }
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Derived fact about the function');
  t.legend('done', 'Derived again by the second method');
  t.legend('path', 'Answers the query');
  const graph = t.graph('functions', input.functions);
  const engine = new Engine(graph, input, t);
  for (const fact of input.facts) {
    if (fact.length === 2) {
      t.legend('target', `${fact[0]} (given)`);
      break;
    }
  }
  for (let k = 0; k < engine.ruleText.length; k++) {
    t.set(`rule ${k + 1}`, engine.ruleText[k]);
  }
  const totals: number[] = [];
  for (let column = 0; column < input.methods.length; column++) {
    const method = input.methods[column];
    if (column > 0) {
      t.note(`The same facts and rules again, this time ${method}: a cell is marked when its fact is derived`);
    }
    totals.push(engine.evaluate(method === 'semi-naive', column));
  }
  const row = engine.firings.addRow('total');
  for (let column = 0; column < totals.length; column++) {
    engine.firings.set(row, column, totals[column]);
  }
  const answers = engine.answer();
  const query = engine.text(input.query);
  if (answers.length === 0) {
    t.note(`${query} holds for nothing`);
  } else if (answers[0] === '') {
    t.note(`${query} holds`);
  } else {
    t.note(`${query} holds for ${answers.join(', ')}`);
  }
  if (totals.length === 2) {
    t.note(`Both methods derive the same facts in the same rounds: ${input.methods[0]} fired rules `
      + `${totals[0]} times, ${input.methods[1]} ${totals[1]} times`);
  }
}
