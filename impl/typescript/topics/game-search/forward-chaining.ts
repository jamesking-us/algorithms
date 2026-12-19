// Forward and backward chaining: derive a goal from facts and if-then rules, from the facts up or from the goal down.
import type { GraphSpec, TracedGraph, TracedStack, Tracer } from '#algoviz';

interface Symbol {
  label: string;
  x: number;
  y: number;
}

interface Rule {
  if: string[];
  then: string;
  x: number;
  y: number;
}

/**
 * Horn rules "if all of these, then that" over named symbols, drawn as an AND-OR graph.
 *
 * Symbols are the first nodes, then one node per rule. Every premise has an arrow into its
 * rule, and every rule an arrow to its conclusion.
 */
class Rules {
  readonly names: string[];
  readonly premises: number[][];
  readonly conclusion: number[];
  readonly facts: number[];
  readonly isFact: boolean[];
  readonly goal: number;

  constructor(input: Input) {
    this.names = input.symbols.map((symbol) => symbol.label);
    this.premises = input.rules.map((rule) => rule.if.map((name) => this.names.indexOf(name)));
    this.conclusion = input.rules.map((rule) => this.names.indexOf(rule.then));
    this.facts = input.facts.map((name) => this.names.indexOf(name));
    this.isFact = new Array<boolean>(this.names.length).fill(false);
    for (const fact of this.facts) {
      this.isFact[fact] = true;
    }
    this.goal = this.names.indexOf(input.goal);
  }

  /** The graph node of a rule. */
  node(rule: number): number {
    return this.names.length + rule;
  }

  drawing(input: Input): GraphSpec {
    const nodes = input.symbols.map((s) => ({ label: s.label, x: s.x, y: s.y }));
    const edges: number[][] = [];
    input.rules.forEach((rule, r) => {
      nodes.push({ label: `r${r + 1}`, x: rule.x, y: rule.y });
      for (const p of this.premises[r]) {
        edges.push([p, this.node(r)]);
      }
      edges.push([this.node(r), this.conclusion[r]]);
    });
    return { directed: true, nodes, edges };
  }

  /** Mark the rules that derived a symbol, all the way down to the facts. */
  showProof(graph: TracedGraph, symbol: number, used: number[]): void {
    graph.markNode(symbol, 'path');
    const r = used[symbol];
    if (r === -1) {
      return; // a fact
    }
    graph.markEdge(this.node(r), symbol, 'path');
    graph.markNode(this.node(r), 'path');
    for (const p of this.premises[r]) {
      graph.markEdge(p, this.node(r), 'path');
      this.showProof(graph, p, used);
    }
  }
}

/**
 * Fire every rule whose premises are all known, until the goal is derived or nothing new follows.
 *
 * Each rule keeps a count of its premises not yet known; the agenda holds symbols known to be
 * true but not yet used.
 */
function forwardChaining(rules: Rules, graph: TracedGraph, t: Tracer): boolean {
  const count = rules.premises.map((p) => p.length);
  for (let r = 0; r < count.length; r++) {
    graph.setValue(rules.node(r), count[r]);
  }
  const known = new Array<boolean>(rules.names.length).fill(false);
  const used = new Array<number>(rules.names.length).fill(-1); // the rule that first derived each symbol
  const agenda = t.queue('agenda', 'rules');
  for (const fact of rules.facts) {
    agenda.push(fact);
    graph.markNode(fact, 'frontier');
  }
  while (!agenda.empty()) {
    const p = agenda.pop();
    if (p === rules.goal) {
      known[p] = true;
      t.note(`${rules.names[p]} is on the agenda: the goal follows from the facts`);
      rules.showProof(graph, p, used);
      return true;
    }
    if (known[p]) {
      continue;
    }
    known[p] = true;
    graph.markNode(p, 'done');
    for (const ruleNode of graph.neighbors(p)) {
      const r = ruleNode - rules.names.length;
      count[r] -= 1;
      graph.setValue(ruleNode, count[r]);
      if (count[r] === 0) {
        // Every premise is known: the rule fires and its conclusion joins the agenda.
        const q = rules.conclusion[r];
        graph.markNode(ruleNode, 'done');
        graph.markEdge(ruleNode, q, 'done');
        if (used[q] === -1 && !rules.isFact[q]) {
          used[q] = r;
        }
        agenda.push(q);
        graph.markNode(q, 'frontier');
      }
    }
  }
  t.note(`The agenda is empty and ${rules.names[rules.goal]} was never derived: it does not follow`);
  return false;
}

/** Work down from the goal: a symbol holds if it is a fact, or if some rule concludes it and
 * every premise of that rule holds. A symbol already being proved further up is not tried again. */
class BackwardChaining {
  readonly rules: Rules;
  readonly graph: TracedGraph;
  readonly t: Tracer;
  readonly known: boolean[];
  readonly used: number[];
  readonly open: boolean[]; // symbols on the stack of goals
  readonly goals: TracedStack<number>;

  constructor(rules: Rules, graph: TracedGraph, t: Tracer) {
    this.rules = rules;
    this.graph = graph;
    this.t = t;
    this.known = new Array<boolean>(rules.names.length).fill(false);
    this.used = new Array<number>(rules.names.length).fill(-1);
    this.open = new Array<boolean>(rules.names.length).fill(false);
    this.goals = t.stack('goals', 'rules');
    for (const fact of rules.facts) {
      this.known[fact] = true;
      graph.markNode(fact, 'done');
    }
  }

  prove(q: number): boolean {
    const rules = this.rules;
    const graph = this.graph;
    if (this.known[q]) {
      return true;
    }
    if (this.open[q]) {
      this.t.note(`${rules.names[q]} is already being proved further up: going round a loop proves nothing`);
      return false;
    }
    this.t.enter('prove', { goal: rules.names[q] });
    this.open[q] = true;
    this.goals.push(q);
    graph.markNode(q, 'active');
    for (let r = 0; r < rules.premises.length; r++) {
      if (rules.conclusion[r] !== q) {
        continue;
      }
      graph.inspect(rules.node(r), q);
      graph.markNode(rules.node(r), 'frontier');
      let holds = true;
      for (const p of rules.premises[r]) {
        if (!this.prove(p)) {
          holds = false;
          break;
        }
      }
      if (holds) {
        this.known[q] = true;
        this.used[q] = r;
        graph.markNode(rules.node(r), 'done');
        graph.markEdge(rules.node(r), q, 'done');
        graph.markNode(q, 'done');
        break;
      }
      graph.markNode(rules.node(r), 'rejected');
    }
    if (!this.known[q]) {
      graph.markNode(q, 'rejected');
    }
    this.goals.pop();
    this.open[q] = false;
    this.t.exit();
    return this.known[q];
  }
}

/** Whether the goal follows from the facts and rules, by the method the input names. */
function solve(input: Input, t: Tracer): boolean {
  const rules = new Rules(input);
  const graph = t.graph('rules', rules.drawing(input));
  graph.markNode(rules.goal, 'target');
  if (input.method === 'forward') {
    return forwardChaining(rules, graph, t);
  }
  const backward = new BackwardChaining(rules, graph, t);
  if (backward.prove(rules.goal)) {
    t.note(`${rules.names[rules.goal]} is proved: the goal follows from the facts`);
    rules.showProof(graph, rules.goal, backward.used);
    return true;
  }
  t.note(`Every rule for ${rules.names[rules.goal]} failed: it does not follow`);
  return false;
}

interface Input {
  symbols: Symbol[];
  rules: Rule[];
  facts: string[];
  goal: string;
  method: string;
}

export function run(input: Input, t: Tracer): void {
  solve(input, t);
}
