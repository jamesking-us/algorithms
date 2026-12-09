## The idea

A formula in conjunctive normal form is a list of clauses, each an OR of literals, where a
literal is a variable `x` or its negation `¬x`. The formula is satisfied when every clause has
at least one true literal. The question is whether some assignment of true and false to the
variables does that. Trying all `2^n` assignments works for tiny formulas only.

DPLL (Davis, Putnam, Logemann, Loveland) is a backtracking search that avoids most of those
assignments with two rules applied after every step:

- **Unit propagation.** If every literal of a clause but one is false, the last one must be
  made true. One forced value often forces another, and so on.
- **Pure literals.** If a variable occurs with only one sign in the clauses that are not yet
  satisfied, making that literal true cannot hurt: it only satisfies clauses.

When neither rule applies, DPLL guesses: it picks an undecided variable, sets it to true and
recurses. If that leads to a clause whose literals are all false (a conflict), it takes back
everything since the guess and tries false. If both fail, the guess before that is revisited.

On screen, the table `clauses` has a row per clause, labelled with the clause, and a column
per variable, holding `1` where the variable occurs plainly and `-1` where it occurs negated.
As variables are assigned, the cells of a clause turn into "True" or "False" literals, using
the colours in the legend. The cell that forces a unit propagation is highlighted just before
it is applied. The table `assignment` shows each variable's value, 1 for true and 0 for
false, coloured as a guess or as forced. The stack `trail` lists the literals made true, in
order, with negative numbers for negated variables; backtracking pops it back to the depth
it had at the guess. The variables `decisions` and `conflicts` count guesses and conflicts.

## Why it works

Both rules are safe. Unit propagation makes the only choice that does not immediately
falsify a clause, so no solution is lost. A pure literal can be set true without loss
because any solution that sets it false still works after flipping it: the only clauses that
change are ones where it appears, and there it appears with the sign that becomes true. The
search is complete because every guess is tried both ways before giving up, so an answer of
"unsatisfiable" really means no assignment works.

**One guess** shows how much propagation does. No clause is a unit and no literal is pure, so
x1 is guessed true. Then `¬x1 ∨ x3` forces x3, `¬x1 ∨ ¬x3 ∨ x4` forces x4, and
`¬x4 ∨ x2 ∨ ¬x3` forces x2: the whole formula is settled by one decision. In **The first
guess leads to a conflict**, x1 = true forces x3, then ¬x2, ¬x4 and x5, and then
`¬x5 ∨ ¬x3` has no true literal left. The trail is popped back to before the guess, x1 is
set false, and propagation finds a solution with x2 true and x3 false. x4 and x5 are never
assigned: every clause is already satisfied, so either value works. **Pure literals settle
the formula** needs no guess at all: x1 occurs only plainly and x2 only negated. Once both
are set, the only open clause is `x3 ∨ ¬x4 ∨ x5`, and making the pure literal x3 true closes
it.

## Cost

Deciding satisfiability is NP-complete, and on hard formulas DPLL takes time exponential in
the number of variables. **All eight clauses over three variables** forbids every one of the
eight assignments, so the search has to refute each one: six guesses, two for x1 and four for
x2, with x3 forced each time and every branch ending in a conflict. Each propagation pass
here scans all clauses, `O(total literals)`, and is repeated after every forced value; real
solvers avoid the rescans with "two watched literals" per clause, so that only clauses that
might have just become units are looked at. Memory is linear in the size of the formula plus
the trail.

## Pitfalls

- **Propagate to a fixed point.** One unit can create the next; stopping after one pass
  leaves forced values unassigned and makes the search guess about them, which is correct but
  wasteful.
- **Undo exactly.** Backtracking must take back the forced assignments made after the guess
  as well as the guess itself. The trail records them in order, so popping it back to its
  depth at the guess restores the state precisely.
- **Pure means pure among the open clauses.** A variable that appears with both signs can
  become pure once the clauses with one sign are satisfied. In **Pure literals settle the
  formula**, x5 appears negated only in `x1 ∨ ¬x5`, so after x1 is set it occurs only
  plainly. Counting the satisfied clauses too would miss that.
- **Undecided is a valid answer.** A satisfying assignment may leave variables unset; each of
  them can take either value.
- **Which variable to guess.** This implementation takes a variable from the first clause not
  yet satisfied. The choice has a large effect on the size of the search, and good heuristics
  are much of what makes practical solvers fast.

## In practice

Modern SAT solvers are DPLL extended with conflict-driven clause learning (CDCL): after a
conflict they work out which earlier decisions caused it, add a new clause that rules out
that combination, and jump back directly to the responsible decision instead of the most
recent one. Together with watched literals, activity-based variable choice and restarts,
this handles industrial formulas with millions of variables. SAT solvers are used for
hardware and software verification, test generation, package dependency resolution,
scheduling and planning, and as the engine inside SMT solvers, which add arithmetic and other
theories on top.
