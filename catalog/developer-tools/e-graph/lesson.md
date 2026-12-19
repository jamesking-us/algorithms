## The idea

An optimiser has rewrite rules: `x * 2` is `x << 1`, `x * 1` is `x`, and so on. The obvious
way to use them is to apply one, replace the expression, and repeat. That is **greedy
rewriting**, and it has a flaw: a rule that helps now can destroy the pattern a better rule
needed. The text `rewriting` at the top of the screen shows this happening.

An **e-graph** avoids the choice by never throwing anything away. It stores many
expressions at once and records which are equal.

- An **e-node** is an operator whose arguments are not expressions but **e-classes**.
- An **e-class** is a set of e-nodes known to be equal.

Each row of the table `e-nodes` is one e-node, such as `e2: e0 * e1`, and the column
`class` says which class it is in now. Two tricks keep it compact. **Hash-consing**: before
a node is added, a table is consulted for an existing node with the same operator and
argument classes, so no term is stored twice. **Union-find**: declaring two classes equal
is a union, and "which class is this node in" is a find.

**Equality saturation** then runs in rounds, counted by `iteration`. In each round every
rule is matched against every class (the column `matches` of the table `rules`), and for
each match the rule's right-hand side is *added* to the graph and its class is united with
the class that matched (the column `merges`). Nothing is replaced. After the unions comes a
**rebuild**: two nodes whose arguments have become equal are now the same term, so their
classes are united too, and the later node is marked "Copy of an earlier node". When a
round adds nothing, the graph is **saturated**: it holds every form the rules can reach.

Last comes **extraction**. Each operator has a cost; the cost of a node is its operator
plus the cheapest member of each argument class. The column `cost` fills in, and the
cheapest term of the root class is `best`.

Everything shown is the real data structure and the real algorithm, with simple quadratic
loops where production code uses indexes. The expressions and rules are a handful written
for this page, typed in as bracketed text like `(* a 2)`.

## Why it works

A union only ever records an equality that a rule justifies, and rebuilding only adds
equalities that follow from those (equal arguments give equal results). So every term in
the root's class equals the original expression, as long as the rules are true. Because
all forms are present together, the order in which rules were applied no longer matters;
the choice is postponed to extraction, which sees everything.

- **shift-or-cancel**: `(a * 2) / 2`. Greedy applies `shift` first, gets `(a << 1) / 2`,
  and no rule fits any more: cost 13. In the e-graph, `a << 1` is added *beside* `a * 2`,
  so `regroup` can still see the product and adds `a * (2 / 2)`. The next round turns
  `2 / 2` into `1`, the one after turns `a * 1` into `a`, and the root class now contains
  the bare leaf `a`: cost 1. Saturated after four rounds with eight e-nodes.
- **saturates-quickly**: `(0 + a) * 1` with three rules. `swap` makes `a + 0` available so
  that `plus-zero` can fire, although greedy also gets there. Six e-nodes, and the last
  round changes nothing.
- **keeps-growing**: `a + (b + (c + d))` with `swap` and `regroup`. These two rules generate
  every ordering and bracketing of the four terms, and the graph is stopped at its limit of
  18 e-nodes. The closing note is explicit: the answer is the best form found, not the best
  there is.

## Cost

One round matches every rule against every class. A pattern with `v` variables can match in
up to n^v ways in a graph of `n` nodes, and associativity and commutativity together make
`n` itself grow exponentially with the size of the expression. That is why every real use
has a node limit, an iteration limit or a time limit. Union and find are almost constant
time; rebuilding is proportional to the nodes touched. Extraction with a cost that adds up
over the arguments is a shortest-path style fixpoint, a few passes over the nodes.

## Pitfalls

- **The rules must be true.** One wrong rule merges classes that are not equal, and from
  then on anything can be "proved". `x / x => 1` is false for `x = 0`, and
  `(x * y) / z => x * (y / z)` is false for integer division. The rules on this page are
  right for exact arithmetic with nothing dividing by zero, and that is all.
- **Saturation is the exception.** Most useful rule sets never saturate. Results then depend
  on the limits and on the order of matching within a round.
- **Cheapest by a local cost only.** Extraction here adds up operator costs and counts a
  shared subterm every time it is used. Costs that depend on sharing or on context make
  extraction itself a hard optimisation problem.
- **Forgetting to rebuild.** After a union, hash-consing keys are stale. Without the rebuild
  step, equal terms sit in different classes and matches are missed.
- **Toy scale.** Real e-graphs hold millions of nodes and index them by operator.

## In practice

E-graphs come from automated theorem provers of around 1980 (Nelson and Oppen), where
they decide equalities between terms. Using them for optimisation, as "equality
saturation", was proposed by Tate, Stepp, Tatlock and Lerner in 2009, and the rebuilding
scheme shown here follows Willsey and co-authors, 2021. Today they are used to optimise
floating-point formulas for accuracy, tensor programs for speed, digital circuits for
size, and inside compiler back ends to pick machine instructions.
[Disjoint set (union-find)](../../hashing/union-find/) is the structure that makes merging
classes cheap; this page uses it with path halving and always keeps the smaller node number
as the name of the class.
[Type inference by unification](../../developer-tools/type-inference/) is another place
where the same structure records that two things must be equal.
