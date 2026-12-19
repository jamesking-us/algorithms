// Prolog-style resolution (SLD): answer a query against facts and rules by taking the first goal, trying
// each clause whose head unifies with it in the order written, replacing the goal by that clause's body,
// and going back to the most recent untried clause whenever a goal cannot be resolved.
import type { TracedGrid, TracedStack, Tracer } from '#algoviz';

type Atom = string[]; // a predicate name followed by its arguments, each a constant or a variable

/** Variables start with a capital letter, as in Prolog; anything else is a constant. */
function isVariable(term: string): boolean {
  return term[0] >= 'A' && term[0] <= 'Z';
}

function atomText(atom: Atom): string {
  return `${atom[0]}(${atom.slice(1).join(', ')})`;
}

function clauseText(clause: Atom[]): string {
  if (clause.length === 1) {
    return `${atomText(clause[0])}.`;
  }
  return `${atomText(clause[0])} :- ${clause
    .slice(1)
    .map((atom) => atomText(atom))
    .join(', ')}.`;
}

/** A program, a substitution built up by unification, and the trail that lets it be undone. */
class Resolution {
  readonly program: Atom[][];
  readonly depthLimit: number;
  readonly stepLimit: number;
  readonly t: Tracer;
  readonly binding = new Map<string, string>(); // what each bound variable stands for
  readonly bound: string[] = []; // the variables bound so far, in order, so that binding can be undone
  steps = 0; // clause heads tried against a goal
  stopped = ''; // why the search was cut short, if it was
  readonly answers: string[][] = [];
  readonly variables: string[] = [];
  readonly uses: number[];
  readonly clauses: TracedGrid;
  readonly pending: TracedStack<string>; // the goals still to prove, the next one on top
  readonly trail: TracedStack<string>;
  readonly found: TracedGrid;

  constructor(program: Atom[][], query: Atom[], depthLimit: number, stepLimit: number, t: Tracer) {
    this.program = program;
    this.depthLimit = depthLimit;
    this.stepLimit = stepLimit;
    this.t = t;
    for (const atom of query) {
      for (const term of atom.slice(1)) {
        if (isVariable(term) && !this.variables.includes(term)) {
          this.variables.push(term);
        }
      }
    }
    this.uses = new Array<number>(program.length).fill(0);
    this.clauses = t.table(
      'program',
      program.map((clause, k) => `${k + 1}: ${clauseText(clause)}`),
      ['used'],
    );
    this.pending = t.symbolStack('goals');
    this.trail = t.symbolStack('bindings');
    this.found = t.table('answers', [], this.variables.length > 0 ? this.variables : ['proved']);
  }

  /** Follow the substitution from a variable to what it stands for now. */
  walk(term: string): string {
    while (this.binding.has(term)) {
      term = this.binding.get(term)!;
    }
    return term;
  }

  /** An atom with the substitution applied to its arguments. */
  resolved(atom: Atom): Atom {
    return [atom[0], ...atom.slice(1).map((term) => this.walk(term))];
  }

  bind(variable: string, term: string): void {
    this.binding.set(variable, term);
    this.bound.push(variable);
    this.trail.push(`${variable} = ${term}`);
  }

  /** Forget every binding made since `length` variables were bound. */
  undo(length: number): void {
    while (this.bound.length > length) {
      this.binding.delete(this.bound.pop()!);
      this.trail.pop();
    }
  }

  /** Make a goal and a clause head equal by binding variables, if that is possible.
   * Bindings made before a mismatch is found are left for the caller to undo. */
  unify(goal: Atom, head: Atom): boolean {
    if (goal[0] !== head[0] || goal.length !== head.length) {
      return false;
    }
    for (let k = 1; k < goal.length; k++) {
      const a = this.walk(goal[k]);
      const b = this.walk(head[k]);
      if (a === b) {
        continue;
      }
      if (isVariable(b)) {
        this.bind(b, a);
      } else if (isVariable(a)) {
        this.bind(a, b);
      } else {
        return false; // two different constants
      }
    }
    return true;
  }

  /** A copy of a clause with variables of its own: X becomes X1 at the first step of a derivation,
   * X2 at the second, and so on. No two steps of one derivation share a depth, so none share a name. */
  renamed(clause: Atom[], depth: number): Atom[] {
    return clause.map((atom) => [atom[0], ...atom.slice(1).map((term) => (isVariable(term) ? `${term}${depth}` : term))]);
  }

  recordAnswer(): void {
    const values = this.variables.map((variable) => this.walk(variable));
    this.answers.push(values);
    const row = this.found.addRow(`answer ${this.answers.length}`);
    if (this.variables.length === 0) {
      this.found.setText(row, 0, 'yes');
      this.t.note('Nothing is left to prove: the query holds. Go back for other proofs');
      return;
    }
    values.forEach((value, k) => {
      this.found.setText(row, k, value);
    });
    const shown = this.variables.map((variable, k) => `${variable} = ${values[k]}`).join(', ');
    this.t.note(`Nothing is left to prove: ${shown}. Go back for more answers`);
  }

  /** Prove the goals in order, depth first, recording an answer each time none are left.
   * The stack on screen holds the same goals, the first of them on top. */
  solve(goals: Atom[], depth: number): void {
    if (goals.length === 0) {
      this.recordAnswer();
      return;
    }
    const goal = this.resolved(goals[0]);
    this.pending.pop();
    this.t.set('goal', atomText(goal));
    if (depth > this.depthLimit) {
      this.stopped =
        `Stopped ${depth} goals deep: ${goal[0]} keeps calling itself with nothing new known. ` +
        'Prolog would go on until it ran out of memory';
      return;
    }
    for (let k = 0; k < this.program.length; k++) {
      const clause = this.program[k];
      if (clause[0][0] !== goal[0] || clause[0].length !== goal.length) {
        continue; // another predicate: Prolog's index never looks at it
      }
      if (this.steps >= this.stepLimit) {
        this.stopped = `Stopped after ${this.steps} resolution steps`;
        return;
      }
      this.steps += 1;
      const fresh = this.renamed(clause, depth);
      const mark = this.bound.length;
      this.clauses.get(k, 0);
      if (this.unify(goal, fresh[0])) {
        this.uses[k] += 1;
        this.clauses.set(k, 0, this.uses[k]);
        // The goal is replaced by the clause's body, with what is known so far filled in.
        const body = fresh.slice(1).map((atom) => this.resolved(atom));
        for (let at = body.length - 1; at >= 0; at--) {
          this.pending.push(atomText(body[at]));
        }
        this.solve([...body, ...goals.slice(1)], depth + 1);
        if (this.stopped !== '') {
          return;
        }
        // Back here for another way to prove the goal: take the body off again.
        for (let i = 0; i < body.length; i++) {
          this.pending.pop();
        }
        this.t.set('goal', atomText(goal));
      }
      this.undo(mark);
    }
    // No clause is left for this goal: put it back and fail back to the choice made before it.
    this.t.note(`No clause is left for ${atomText(goal)}: go back to the choice before it`);
    this.pending.push(atomText(goals[0]));
  }
}

/** Run a query and return the finished search: its answers and whether it was cut short. */
function answer(input: Input, t: Tracer): Resolution {
  const query = input.query;
  const search = new Resolution(input.program, query, input.depth_limit, input.step_limit, t);
  t.note(`Query: ${query.map((atom) => atomText(atom)).join(', ')}?`);
  for (let at = query.length - 1; at >= 0; at--) {
    search.pending.push(atomText(query[at]));
  }
  search.solve(query, 1);
  if (search.stopped === '') {
    t.set('goal', null);
  }
  t.set('steps', search.steps);
  if (search.stopped !== '') {
    t.note(search.stopped);
  } else if (search.answers.length === 0) {
    t.note('Every clause has been tried and none led to a proof: the answer is no');
  } else {
    const count = search.answers.length;
    t.note(`No clause is left to try: ${count} ${count === 1 ? 'answer' : 'answers'} in all`);
  }
  return search;
}

interface Input {
  program: Atom[][];
  query: Atom[];
  depth_limit: number;
  step_limit: number;
}

export function run(input: Input, t: Tracer): void {
  answer(input, t);
}
