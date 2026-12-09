## The idea

A 2-SAT problem is a `formula` of clauses joined by "and", each clause an "or" of two
**literals**: a variable such as x1 or its negation ¬x1. The question is whether some choice of
true and false for the variables makes every clause true.

A clause (a ∨ b) says: if a is false, b must be true, and if b is false, a must be true. So it
becomes two implications, ¬a → b and ¬b → a. The graph has one node per literal, the
variables along the top and their negations along the bottom, and one edge per implication.
Following edges from a literal reaches everything that must be true once it is.

The algorithm finds the strongly connected components of this graph with Kosaraju's
algorithm, as in the strongly connected components topic: `pass` 1 is a depth-first search
that stacks each node on `finished` as it finishes (blue), and `pass` 2 pops the stack and
walks edges backwards, writing each component's number beside its nodes (green). Then each
variable is decided: the true literal turns red, the false one grey, and the value joins the
list of variables.

## Why it works

Literals in one component imply each other, so they must all have the same value. If x and ¬x
are in one component, x forces ¬x and ¬x forces x, and nothing works. That is **Unsatisfiable:
x1 implies ¬x1 and back**: x1 → x3 → ¬x1 and ¬x1 → x2 → x1.

Otherwise the component numbers decide. Kosaraju's second pass numbers the components in
topological order: an edge between two components always goes from the lower number to the
higher one. Make x true when its component has the higher number, false when ¬x's does. To
see that every clause (a ∨ b) holds, suppose both a and b came out false. Then a's number is
below ¬a's, and b's below ¬b's. The edges ¬a → b and ¬b → a give ¬a's number at most b's, and
¬b's at most a's. Chained together: a < ¬a ≤ b < ¬b ≤ a, which is impossible.

The rule reads naturally. A literal late in topological order leads to little that is
decided after it; in particular it does not lead to its own negation, which would have to come
later still.

## Cost

With n variables and m clauses the graph has 2n nodes and at most 2m edges. Each pass of
Kosaraju's algorithm visits every node and edge once, and so does the final check: `O(n + m)`
time and space.

## Pitfalls

- **Only one implication per clause.** Both ¬a → b and ¬b → a are needed. Leave one out and
  the argument above breaks, and so do the answers.
- **The direction of the rule.** Tarjan's algorithm numbers components in reverse topological
  order, so with it x is true when its component number is the lower one. Mixing the two
  conventions produces values that break clauses.
- **A clause with one literal.** "x must be true" is the clause (x ∨ x), which gives the single
  edge ¬x → x. Then ¬x cannot be chosen: its component comes before x's.
- **Free variables.** In **A chain of implications forces values** x1 → x2 → x3 → ¬x1 forces x1
  false, and then x4 and x3 must be true. x2 could be either; the rule picks true. The result is
  one satisfying assignment, not the only one.

## In practice

2-SAT turns up wherever each item has exactly two options and the rules forbid pairs of
choices: placing map labels above or below their points, putting each worker on one of two
shifts, choosing an orientation for each piece in a layout. Three literals per clause is a different
world: 3-SAT is NP-complete, and close relatives of 2-SAT such as satisfying as many
clauses as possible or satisfying them all with the fewest true variables are NP-hard. Pick
**Satisfiable** to see the general case: six components, among them ¬x1 and x2 together, which
the clauses (x1 ∨ x2) and (¬x1 ∨ ¬x2) make equivalent.
