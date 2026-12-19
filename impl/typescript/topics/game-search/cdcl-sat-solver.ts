// Conflict-driven clause learning (CDCL): a SAT solver that guesses and propagates like DPLL, but after
// each conflict works out which earlier assignments caused it, records that as a new clause, and jumps
// straight back to the level where the new clause forces a value. With learning switched off it is plain
// chronological backtracking, for comparison.
import type { TracedGrid, TracedStack, Tracer } from '#algoviz';

function literalText(literal: number): string {
  return literal > 0 ? `x${literal}` : `¬x${-literal}`;
}

function clauseText(clause: number[]): string {
  if (clause.length === 0) {
    return 'the empty clause';
  }
  return clause.map((literal) => literalText(literal)).join(' ∨ ');
}

/** The resolvent of two clauses on a variable that one has plainly and the other negated:
 * every other literal of both, each once, the first clause's literals first. */
function resolve(clause: number[], reason: number[], variable: number): number[] {
  const result = clause.filter((literal) => Math.abs(literal) !== variable);
  for (const literal of reason) {
    if (Math.abs(literal) !== variable && !result.includes(literal)) {
      result.push(literal);
    }
  }
  return result;
}

/**
 * A formula over variables x1..xn: every clause must have at least one true literal.
 *
 * A literal is a variable number, negative for "not". The trail lists the literals made true, in order;
 * each has a decision level (how many guesses were in force when it was made) and, unless it was a
 * guess, a reason: the clause that forced it.
 */
class Solver {
  readonly variables: number;
  readonly clauses: number[][] = [];
  readonly names: string[] = []; // c1, c2, ... for the formula's clauses and L1, L2, ... for learned ones
  readonly t: Tracer;
  readonly table: TracedGrid;
  readonly shown: TracedStack<string>;
  readonly value: number[]; // +1 true, -1 false, 0 not yet decided
  readonly levelOf: number[];
  readonly reason: number[]; // the clause that forced the variable, -1 for a guess
  readonly trail: number[] = [];
  readonly levelStart: number[] = []; // the length of the trail when each guess was made
  readonly flipped: boolean[] = []; // without learning: whether a level's guess has been tried both ways
  learned = 0;
  decisions = 0;
  conflicts = 0;

  constructor(variables: number, clauses: number[][], t: Tracer) {
    this.variables = variables;
    this.t = t;
    const names: string[] = [];
    for (let v = 1; v <= variables; v++) {
      names.push(`x${v}`);
    }
    this.table = t.table('clauses', [], names);
    this.shown = t.symbolStack('trail');
    this.value = new Array<number>(variables + 1).fill(0);
    this.levelOf = new Array<number>(variables + 1).fill(0);
    this.reason = new Array<number>(variables + 1).fill(-1);
    for (const clause of clauses) {
      this.addClause(clause, `c${this.clauses.length + 1}`);
    }
  }

  /** Append a clause to the formula and to the table: +1 or -1 where a variable occurs. */
  addClause(clause: number[], name: string): number {
    const row = this.table.addRow(`${name}: ${clauseText(clause)}`);
    for (const literal of clause) {
      this.table.set(row, Math.abs(literal) - 1, literal > 0 ? 1 : -1);
    }
    this.clauses.push(clause);
    this.names.push(name);
    return row;
  }

  level(): number {
    return this.levelStart.length;
  }

  /** +1 if the literal is true, -1 if it is false, 0 if its variable is undecided. */
  literalValue(literal: number): number {
    const value = this.value[Math.abs(literal)];
    return literal > 0 ? value : -value;
  }

  /** Make a literal true at the current level: a guess (reason -1), or forced by a clause. */
  assign(literal: number, reason: number): void {
    const v = Math.abs(literal);
    this.value[v] = literal > 0 ? 1 : -1;
    this.levelOf[v] = this.level();
    this.reason[v] = reason;
    this.trail.push(literal);
    const why = reason === -1 ? 'guess' : this.names[reason];
    this.shown.push(`${literalText(literal)} @${this.level()} ${why}`);
    this.clauses.forEach((clause, c) => {
      if (clause.includes(literal)) {
        this.table.mark(c, v - 1, 'done');
      } else if (clause.includes(-literal)) {
        this.table.mark(c, v - 1, 'visited');
      }
    });
  }

  /** Take back every assignment made since the trail was `length` long. */
  undoTo(length: number): void {
    while (this.trail.length > length) {
      const literal = this.trail.pop()!;
      const v = Math.abs(literal);
      this.shown.pop();
      this.value[v] = 0;
      this.clauses.forEach((clause, c) => {
        if (clause.includes(literal) || clause.includes(-literal)) {
          this.table.mark(c, v - 1, 'idle');
        }
      });
    }
  }

  /** Drop every decision level above `level`. */
  jumpBack(level: number): void {
    if (level < this.level()) {
      this.undoTo(this.levelStart[level]);
      this.levelStart.splice(level);
      this.flipped.splice(level);
    }
    this.t.set('level', this.level());
  }

  /** Make every forced assignment. Returns the number of a clause with every literal false, or -1. */
  propagate(): number {
    let changed = true;
    while (changed) {
      changed = false;
      for (let c = 0; c < this.clauses.length; c++) {
        const clause = this.clauses[c];
        if (clause.some((literal) => this.literalValue(literal) > 0)) {
          continue;
        }
        const left = clause.filter((literal) => this.literalValue(literal) === 0);
        if (left.length === 0) {
          return c;
        }
        if (left.length === 1) {
          // A unit clause: its last literal must be true, and the clause is the reason.
          this.assign(left[0], c);
          changed = true;
        }
      }
    }
    return -1;
  }

  /** Guess true for the lowest-numbered undecided variable. False if every clause is already satisfied. */
  decide(): boolean {
    if (this.clauses.every((clause) => clause.some((literal) => this.literalValue(literal) > 0))) {
      return false;
    }
    let v = 1;
    while (this.value[v] !== 0) {
      v += 1;
    }
    this.levelStart.push(this.trail.length);
    this.flipped.push(false);
    this.decisions += 1;
    this.t.set('decisions', this.decisions);
    this.t.set('level', this.level());
    this.assign(v, -1);
    return true;
  }

  /**
   * Work back from a conflict to a clause that the formula implies and that rules it out.
   *
   * Start from the clause with every literal false. While it has more than one literal from the
   * current level, resolve it with the reason of the one assigned last. What is left has a single
   * literal from the current level: the first unique implication point. At level 0 nothing was
   * guessed, so the resolving goes on until no literal is left at all.
   */
  analyse(conflict: number): number[] {
    const t = this.t;
    let clause = [...this.clauses[conflict]];
    t.set('resolvent', clauseText(clause));
    let position = this.trail.length - 1;
    const keep = this.level() > 0 ? 1 : 0;
    while (clause.filter((literal) => this.levelOf[Math.abs(literal)] === this.level()).length > keep) {
      while (!clause.includes(-this.trail[position])) {
        position -= 1;
      }
      const v = Math.abs(this.trail[position]);
      const because = this.reason[v];
      this.table.mark(because, v - 1, 'active');
      clause = resolve(clause, this.clauses[because], v);
      t.note(
        `${literalText(this.trail[position])} was forced by ${this.names[because]}: ` +
          `resolving on x${v} leaves ${clauseText(clause)}`,
      );
      t.set('resolvent', clauseText(clause));
      this.table.mark(because, v - 1, 'done');
    }
    return clause;
  }

  /** Add a learned clause, jump back to the deepest level of its other literals, and make its
   * one literal from the conflict level true: the clause now forces it. */
  learn(clause: number[]): void {
    let asserting = 0;
    let back = 0;
    for (const literal of clause) {
      if (this.levelOf[Math.abs(literal)] === this.level()) {
        asserting = literal;
      } else if (this.levelOf[Math.abs(literal)] > back) {
        back = this.levelOf[Math.abs(literal)];
      }
    }
    this.learned += 1;
    this.t.note(
      `Learn L${this.learned}: ${clauseText(clause)}. Jump back to level ${back}, ` +
        `where it forces ${literalText(asserting)}`,
    );
    this.jumpBack(back);
    const row = this.addClause(clause, `L${this.learned}`);
    for (const literal of clause) {
      if (literal !== asserting) {
        this.table.mark(row, Math.abs(literal) - 1, 'visited');
      }
    }
    this.t.set('resolvent', null);
    this.assign(asserting, row);
  }

  /** Without learning: return to the most recent guess not yet tried both ways and flip it.
   * False if there is none left. */
  backtrack(): boolean {
    while (this.level() > 0 && this.flipped[this.flipped.length - 1]) {
      this.jumpBack(this.level() - 1);
    }
    if (this.level() === 0) {
      return false;
    }
    const guess = this.trail[this.levelStart[this.levelStart.length - 1]];
    this.t.note(`Take back the latest guess not yet tried both ways, x${Math.abs(guess)}, and try it false`);
    this.undoTo(this.levelStart[this.levelStart.length - 1]);
    this.flipped[this.flipped.length - 1] = true;
    this.t.set('level', this.level());
    this.assign(-guess, -1);
    return true;
  }

  /** Propagate, guess, and on every conflict either learn a clause and jump back, or backtrack. */
  solve(learning: boolean): boolean {
    this.t.set('level', 0);
    while (true) {
      const conflict = this.propagate();
      if (conflict === -1) {
        if (!this.decide()) {
          return true;
        }
        continue;
      }
      this.conflicts += 1;
      this.t.set('conflicts', this.conflicts);
      for (const literal of this.clauses[conflict]) {
        this.table.mark(conflict, Math.abs(literal) - 1, 'target');
      }
      this.t.note(`Conflict: every literal of ${this.names[conflict]} is false`);
      let clause: number[] = [];
      if (learning) {
        clause = this.analyse(conflict);
      }
      for (const literal of this.clauses[conflict]) {
        this.table.mark(conflict, Math.abs(literal) - 1, 'visited');
      }
      if (!learning) {
        if (!this.backtrack()) {
          return false;
        }
      } else if (clause.length === 0) {
        return false;
      } else {
        this.learn(clause);
      }
    }
  }
}

function tally(solver: Solver): string {
  const guesses = solver.decisions === 1 ? '1 guess' : `${solver.decisions} guesses`;
  const clashes = solver.conflicts === 1 ? '1 conflict' : `${solver.conflicts} conflicts`;
  return `${guesses}, ${clashes}`;
}

/** A satisfying assignment (+1 true, -1 false, 0 either, for x1..xn) or null, and the solver that found it. */
function satisfiable(variables: number, clauses: number[][], learning: boolean, t: Tracer): [number[] | null, Solver] {
  t.legend('done', 'True');
  t.legend('visited', 'False');
  t.legend('target', 'Conflict');
  t.legend('active', 'Resolved on');
  const solver = new Solver(variables, clauses, t);
  if (solver.solve(learning)) {
    t.note(`Satisfiable: every clause has a true literal (${tally(solver)})`);
    return [solver.value.slice(1), solver];
  }
  if (learning) {
    t.note(`Resolving reached the empty clause, which nothing satisfies: unsatisfiable (${tally(solver)})`);
  } else {
    t.note(`Unsatisfiable: every guess has failed both ways (${tally(solver)})`);
  }
  return [null, solver];
}

interface Input {
  variables: number;
  clauses: number[][];
  learning: boolean;
}

export function run(input: Input, t: Tracer): void {
  satisfiable(input.variables, input.clauses, input.learning, t);
}
