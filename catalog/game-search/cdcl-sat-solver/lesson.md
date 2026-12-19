## The idea

[DPLL](../../game-search/dpll-sat-solver/) decides whether a formula in conjunctive normal
form can be made true by guessing a variable, propagating what the guess forces, and taking
the guess back when some clause ends up with every literal false. Its weakness is that it
forgets. A conflict that depended on two of the five guesses in force is refuted once, and
then met again under every combination of the other three.

**Conflict-driven clause learning** (CDCL) keeps the guessing and the propagation and changes
what happens at a conflict:

1. **Analyse.** Work back from the clause that failed to the assignments that caused it.
2. **Learn.** Write that cause down as a new clause. The formula implies it, so adding it
   loses no solution, and from now on propagation itself steers away from the mistake.
3. **Jump back.** Undo guesses as far as the learned clause allows, which is often further
   than the latest one, and carry on from there with the learned clause forcing a value.

The table `clauses` has a row per clause, named `c1`, `c2`, ... and a column per variable,
holding `1` where the variable occurs plainly and `-1` where it is negated. Assigning a
variable colours its cells "True" or "False". The stack `trail` lists every literal made
true, in order, as `x4 @3 c1`: the literal, its **decision level** (how many guesses were in
force when it was set), and why it was set, either `guess` or the clause that forced it.
At a conflict the failed clause is coloured "Conflict", the variable `resolvent` shows the
clause being worked on, and learned clauses join the table as `L1`, `L2`, ...

Everything on screen is the real algorithm on small hand-written formulas. What is left out
is what makes industrial solvers fast rather than what makes them correct; see "In practice".

## Why it works

Analysis is **resolution**. If one clause contains `x` and another `¬x`, then every other
literal of the two, taken together, forms a clause that both imply: whichever value `x` has,
one of the two needs help from its other literals. The failed clause has every literal
false. Take the literal in it that was assigned last; it was forced by some clause, its
reason. Resolving the two removes that variable and leaves a clause that is still entirely
false and still implied by the formula. Repeat.

The solver stops resolving when exactly one literal of the current decision level is left.
That literal is the **first unique implication point**: the single assignment at this level
through which the whole conflict passed. After jumping back to the deepest level of the
*other* literals, they are all still false and that one is unassigned, so the learned clause
is a unit and forces it the other way.

In **learned-clause** the guesses x1, x2, x3 force x4 (by `c1`) and x5 (by `c2`), and `c3`
fails. Resolving `c3` with `c2` on x5 leaves `¬x1 ∨ ¬x4`. Only x4 is from level 3, so that is
the clause learned. Two things are worth noticing. The clause blames x4, not the guess x3:
x4 is what x1 cannot coexist with, however x4 came about. And x2 is not in it, so the solver
jumps from level 3 to level 1, skipping the guess on x2 altogether. There `L1` forces ¬x4,
propagation runs into `c5`, and the second analysis resolves through `c4` and then through
`L1` itself to reach `¬x1`: x1 can never be true. The solver returns to level 0 and finishes
with 2 conflicts.

**no-learning** is the same formula with the same order of guesses, and with analysis
replaced by "flip the latest guess". It meets 5 conflicts. The extra three are the same two
mistakes found again: under x3 false it guesses x4 and hits `c3` once more, and under x2
false it repeats both.

At level 0 nothing was guessed, so a conflict there cannot be blamed on a guess. Resolution
then runs until no literal is left: the **empty clause**, which no assignment satisfies. In
**unsatisfiable**, three pigeons must each take one of two holes and no hole takes two. One
guess leads to learning `¬x1`, and the next conflict, at level 0, resolves down to the empty
clause. The chain of notes is a proof that the formula has no solution.

## Cost

Deciding satisfiability is NP-complete and CDCL is still exponential in the worst case;
pigeonhole formulas like the one in **unsatisfiable**, scaled up, are a classic family that
resolution-based solvers provably cannot handle in polynomial time. Each conflict costs one
resolution per forced literal walked back over, and here each propagation pass scans every
clause, `O(total literals)`. The price of learning is memory: every conflict adds a clause,
and each clause slows propagation a little. **easy** is the other end of the range: one
guess, no conflict, nothing learned, and the cost is just propagation.

## Pitfalls

- **Resolve in trail order.** The literal to resolve on is the most recently assigned one in
  the clause. Picking another can leave two literals of the current level and no unit after
  the jump.
- **Jump to the right level.** The target is the deepest level among the learned clause's
  other literals, not the conflict level minus one. Going less far leaves the clause
  unsatisfied rather than unit; going further throws away sound work.
- **A learned clause is a reason like any other.** In **learned-clause** the second analysis
  resolves through `L1`. A solver that only keeps reasons for original clauses cannot finish
  that derivation.
- **Level 0 is special.** A literal forced with no guess in force is true in every solution.
  A conflict there means unsatisfiable, and there is nothing to jump back to.
- **What this version leaves out.** It scans all clauses to propagate, always guesses the
  lowest-numbered free variable as true, never restarts and never deletes a learned clause.
  Those choices keep the picture readable; they are not what a production solver does.

## In practice

CDCL is what made SAT solving an everyday tool: hardware and software verification, package
dependency resolution, scheduling, and the core of SMT solvers. The solvers add four things
to what is shown here. **Two watched literals** per clause let propagation look only at
clauses that might just have become unit. **Activity-based branching** guesses the variables
that appeared in recent conflicts. **Restarts** drop all guesses now and then while keeping
the learned clauses, which gets the search out of unlucky corners. **Clause deletion** throws
away learned clauses that have stopped being useful, since keeping them all would exhaust
memory. The learned clauses also give a checkable certificate: an unsatisfiable answer can be
written out as its chain of resolution steps and verified by a much simpler program.
