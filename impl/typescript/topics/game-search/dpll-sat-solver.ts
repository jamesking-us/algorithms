// DPLL: decide whether a formula in conjunctive normal form can be made true, by guessing and propagating.
import type { TracedGrid, TracedStack, Tracer } from '#algoviz';

function literalText(literal: number): string {
  return literal > 0 ? `x${literal}` : `¬x${-literal}`;
}

function clauseText(clause: number[]): string {
  return clause.map((literal) => literalText(literal)).join(' ∨ ');
}

/**
 * A formula over variables x1..xn: every clause must have at least one true literal.
 *
 * A literal is a variable number, negative for "not". The table has a row for every clause and
 * a column for every variable, holding +1 or -1 where the variable occurs.
 */
class Dpll {
  readonly variables: number;
  readonly clauses: number[][];
  readonly t: Tracer;
  readonly occurs: number[][] = []; // the clauses each variable is in
  readonly table: TracedGrid;
  readonly assignment: TracedGrid;
  readonly trail: TracedStack<number>;
  readonly value: number[]; // +1 true, -1 false, 0 not yet decided
  decisions = 0;
  conflicts = 0;

  constructor(variables: number, clauses: number[][], t: Tracer) {
    this.variables = variables;
    this.clauses = clauses;
    this.t = t;
    const names: string[] = [];
    for (let v = 1; v <= variables; v++) {
      names.push(`x${v}`);
    }
    const signs: (number | null)[][] = clauses.map(() => new Array<number | null>(variables).fill(null));
    for (let v = 0; v <= variables; v++) {
      this.occurs.push([]);
    }
    clauses.forEach((clause, c) => {
      for (const literal of clause) {
        signs[c][Math.abs(literal) - 1] = literal > 0 ? 1 : -1;
        this.occurs[Math.abs(literal)].push(c);
      }
    });
    this.table = t.grid('clauses', { values: signs, row_labels: clauses.map((c) => clauseText(c)), col_labels: names });
    this.assignment = t.table('assignment', ['value'], names);
    this.trail = t.stack('trail');
    this.value = new Array<number>(variables + 1).fill(0);
  }

  /** +1 if the literal is true, -1 if it is false, 0 if its variable is undecided. */
  literalValue(literal: number): number {
    const value = this.value[Math.abs(literal)];
    return literal > 0 ? value : -value;
  }

  /** Make a literal true: a guess, or forced by the clauses. */
  assign(literal: number, decision: boolean): void {
    const v = Math.abs(literal);
    this.value[v] = literal > 0 ? 1 : -1;
    this.trail.push(literal);
    this.assignment.set(0, v - 1, literal > 0 ? 1 : 0);
    this.assignment.mark(0, v - 1, decision ? 'pivot' : 'path');
    for (const c of this.occurs[v]) {
      this.table.mark(c, v - 1, this.literalValue(this.signIn(c, v)) > 0 ? 'done' : 'rejected');
    }
  }

  /** The literal of variable v in clause c. */
  signIn(c: number, v: number): number {
    for (const literal of this.clauses[c]) {
      if (Math.abs(literal) === v) {
        return literal;
      }
    }
    return 0;
  }

  /** Take back every assignment made since the trail was `depth` long. */
  undo(depth: number): void {
    while (this.trail.size() > depth) {
      const v = Math.abs(this.trail.pop());
      this.value[v] = 0;
      this.assignment.clear(0, v - 1);
      this.assignment.mark(0, v - 1, 'idle');
      for (const c of this.occurs[v]) {
        this.table.mark(c, v - 1, 'idle');
      }
    }
  }

  satisfied(c: number): boolean {
    return this.clauses[c].some((literal) => this.literalValue(literal) > 0);
  }

  /** The literals of a clause whose variables are undecided. */
  openLiterals(c: number): number[] {
    return this.clauses[c].filter((literal) => this.literalValue(literal) === 0);
  }

  /** Make every forced assignment. Returns false if some clause can no longer be satisfied. */
  propagate(): boolean {
    while (true) {
      let forced = false;
      for (let c = 0; c < this.clauses.length; c++) {
        if (this.satisfied(c)) {
          continue;
        }
        const left = this.openLiterals(c);
        if (left.length === 0) {
          this.conflicts += 1;
          this.t.set('conflicts', this.conflicts);
          this.t.note(`Every literal of ${clauseText(this.clauses[c])} is false: a conflict`);
          return false;
        }
        if (left.length === 1) {
          // A unit clause: its last literal must be true.
          this.table.mark(c, Math.abs(left[0]) - 1, 'active');
          this.t.note(`Only ${literalText(left[0])} is left in ${clauseText(this.clauses[c])}: it must be true`);
          this.assign(left[0], false);
          forced = true;
          break;
        }
      }
      if (forced) {
        continue;
      }
      // A pure literal: a variable that occurs with only one sign in the clauses still open.
      for (let v = 1; v <= this.variables; v++) {
        if (this.value[v] !== 0) {
          continue;
        }
        let signs = 0; // bit 1: occurs positive, bit 2: occurs negative
        for (const c of this.occurs[v]) {
          if (!this.satisfied(c)) {
            signs |= this.signIn(c, v) > 0 ? 1 : 2;
          }
        }
        if (signs === 1 || signs === 2) {
          const literal = signs === 1 ? v : -v;
          this.t.note(`x${v} occurs only as ${literalText(literal)} in the open clauses: make it true`);
          this.assign(literal, false);
          forced = true;
          break;
        }
      }
      if (!forced) {
        return true;
      }
    }
  }

  /** Propagate, then guess a variable both ways in turn, backtracking from conflicts. */
  solve(): boolean {
    if (!this.propagate()) {
      return false;
    }
    let undecided = 0;
    for (let c = 0; c < this.clauses.length; c++) {
      if (!this.satisfied(c)) {
        undecided = Math.abs(this.openLiterals(c)[0]); // a variable of the first open clause
        break;
      }
    }
    if (undecided === 0) {
      return true; // every clause is satisfied
    }
    for (const literal of [undecided, -undecided]) {
      const depth = this.trail.size();
      this.decisions += 1;
      this.t.set('decisions', this.decisions);
      this.t.note(`Guess x${undecided} = ${literal > 0 ? 'true' : 'false'}`);
      this.assign(literal, true);
      if (this.solve()) {
        return true;
      }
      this.undo(depth);
    }
    return false;
  }
}

function tally(decisions: number, conflicts: number): string {
  const guesses = decisions === 1 ? '1 guess' : `${decisions} guesses`;
  const clashes = conflicts === 1 ? '1 conflict' : `${conflicts} conflicts`;
  return `${guesses}, ${clashes}`;
}

/** A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn), or null if there is none. */
function satisfiable(variables: number, clauses: number[][], t: Tracer): number[] | null {
  t.legend('pivot', 'Guess');
  t.legend('path', 'Forced');
  t.legend('done', 'True');
  t.legend('rejected', 'False');
  const dpll = new Dpll(variables, clauses, t);
  if (!dpll.solve()) {
    t.note(`Unsatisfiable: every guess ends in a conflict (${tally(dpll.decisions, dpll.conflicts)})`);
    return null;
  }
  t.note(`Satisfiable: every clause has a true literal (${tally(dpll.decisions, dpll.conflicts)})`);
  return dpll.value.slice(1);
}

interface Input {
  variables: number;
  clauses: number[][];
}

export function run(input: Input, t: Tracer): void {
  satisfiable(input.variables, input.clauses, t);
}
