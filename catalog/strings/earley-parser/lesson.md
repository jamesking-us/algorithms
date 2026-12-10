## The idea

Earley's algorithm (1970) decides whether a context-free grammar derives a string, for
**any** context-free grammar: left-recursive, ambiguous, whatever its shape. It reads the
string once, left to right, and keeps a record of every way the grammar could be partway
through a rule.

That record is made of **items**. An item is a rule with a dot in its body and an origin:
`(E→E+·T, 0)` says "a rule `E→E+T` began at position 0, and `E+` of it has been read". The
**chart** has a column for each position 0 … n of the input; column k holds the items that are
possible after reading the first k characters. On screen the chart is the table `chart`: one
row per dotted rule, one column per position, and a cell lists the origins of the items it
holds, so the cell in row `E→E+·T`, column 2 showing `0` is the item above in column 2.

The columns are filled in order. Each item placed in the current column also goes on the
`agenda`, and the algorithm takes items off the agenda one at a time (*Being processed*, then
*Processed*) and applies one of three steps:

- **Predict.** The dot is before a nonterminal B: every rule for B may start here, so add
  `(B→·γ, k)` to column k.
- **Scan.** The dot is before a terminal: if the next input character is that terminal, the
  item with the dot moved past it goes into column k + 1.
- **Complete.** The dot is at the end: the rule for its head A has been read in full, from its
  origin j to k. Every item in column j that was waiting for an A, with the dot before A,
  steps over it into column k. The cells it reads in column j flash.

Column 0 starts with the rules for the start symbol. The input is accepted if the last column
holds a rule for the start symbol read in full from origin 0, marked *Accepting item*. If some
column after a scan is empty, nothing can read the next character and the input is rejected
on the spot.

## Why it works

An item `(A→α·β, j)` is in column k exactly when two things hold: `α` derives the input
between positions j and k, and some derivation from the start symbol can use `A` at position
j. Predict adds only rules that some item is waiting for; scan and complete move the dot only
over a terminal that is really there or a nonterminal really derived. Conversely, every
partial derivation consistent with the input so far is reached by some sequence of the three
steps. So the accepting item appears in the last column exactly when the whole input is
derived from the start symbol.

Two features make the method general. Left recursion is harmless: predicting `E→·E+T` from
itself adds an item that is already there, so nothing loops, and **x+x\*x: left-recursive
rules, accepted** parses a grammar that would send a recursive descent parser into endless
recursion. And ambiguity is absorbed: an item is added only once per column, however many
ways lead to it. In **x+x\*x with E → E+E | E\*E | x: two parse trees, nothing stored twice**
the string can be read as `(x+x)*x` or as `x+(x*x)`. The last column holds both accepting
items, `(E→E*E·, 0)` and `(E→E+E·, 0)`. Each of them completes an `E` from 0 to 5, so the
items waiting for that `E`, such as `(E→E·+E, 0)`, are reached twice, but stored once: the
cell in row `E→E·+E`, column 5 lists the origins 0, 2 and 4, each a single item.

**x+\*x: no item can read \*, rejected at once** shows the early stop: after `x+` every item in
column 2 expects an `x`, so scanning `*` puts nothing in column 3. **x\*x+: every character
is read, but no rule finishes** reaches the last column, but the only items there are waiting
for a `T` that never comes.

## Cost

Let n be the length of the input. A column can hold O(n) items for each dotted rule, one per
origin. Completing an item with origin j may look at every item in column j, so one column
costs O(n²) and the whole parse O(n³) time, with O(n²) space for the chart. That bound
holds for every context-free grammar, as for CYK, but without first converting the grammar to
Chomsky normal form.

The bound drops when the grammar is kinder. For unambiguous grammars each column costs
O(n), giving O(n²) in all, and for most grammars that LR parsers handle, including the
expression grammar here, a column holds a bounded number of items and the parse takes O(n)
(right recursion needs a refinement by Leo, 1991, to stay linear). **x+x\*x: left-recursive
rules, accepted** adds 26 items to its 6 columns.

## Pitfalls

- **Empty rules.** This version needs every body to be non-empty. With a rule `A→ε`, an item
  can be completed in the very column where it started, and items added to that column later
  may still be waiting for `A`. The standard fix (Aycock and Horspool, 2002) is to step over
  nullable nonterminals directly when predicting.
- **Duplicates.** An item must be added to a column only if it is not already there. Without
  that check, left recursion predicts forever and ambiguity multiplies the work.
- **The origin matters.** `(E→E·+T, 0)` and `(E→E·+T, 2)` are different items. Merging them
  loses where a rule began, and completion then advances the wrong items.
- **Recognising is not parsing.** The chart says yes or no. To build a parse tree, keep for
  each item the items it came from, or walk the finished chart backwards. With an ambiguous
  grammar there may be exponentially many trees, so parsers return a shared forest.

## In practice

Earley parsing is the tool of choice when the grammar is not under the parser writer's
control or is ambiguous by nature: natural language processing (it was used with
unification grammars and is the basis of NLTK's chart parsers), grammars written by users,
and parser generators that accept any context-free grammar, such as Marpa and the Lark
library for Python. Programming languages mostly use LL or LR parsers instead, which are
faster but accept fewer grammars; **Recursive descent parsing** is the hand-written LL
approach.

The three steps reappear elsewhere: GLR parsing does the same work over an LR automaton, and
probabilistic Earley parsers attach probabilities to items to find the most likely parse of a
sentence or the probability of a prefix in speech recognition.
