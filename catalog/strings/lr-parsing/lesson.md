## The idea

A grammar says what counts as a sentence: an `E` is an `E`, a `+` and a `T`, or just a `T`.
A parser has to run this backwards, from the tokens to the rules that produced them. An
**LR parser** does it bottom-up with two moves and a stack.

- **Shift**: push the next token.
- **Reduce**: the top of the stack is the body of a rule, such as `T*F`. Pop it and push
  the rule's head, `T`.

The input is accepted when it has all been reduced to the start symbol. The only difficulty
is knowing which move to make, and LR parsing answers that with a table computed from the
grammar before any input is seen.

The table's rows are **states**. A state is a set of **items**: rules with a dot marking
how much of the body has been read. `E→E+·T` means "an `E` and a `+` are on the stack, a
`T` should follow". The states are found by starting from `E'→·E` and repeatedly asking
"which items can the dot be in after reading this symbol?". Each row label on screen shows
the items that define the state.

The table `table` is then filled in. Moving the dot over a terminal is a shift, written
`s5`: shift and go to state 5. Moving it over a nonterminal fills the **goto** columns on
the right. An item with the dot at the end, such as `T→T*F·`, is a reduction, written `r3`
for rule 3. The question is on which next tokens to reduce. **SLR(1)**, the variant here,
reduces by a rule for `A` exactly on the tokens that can follow an `A` somewhere in a
sentence, the set FOLLOW(A). `acc` means accept.

Parsing then needs no thought. The stack `states` holds state numbers and the stack
`symbols` the matching symbols. The top state and the token under the pointer `next` select
one cell. On a shift the token is pushed and becomes a leaf of the `parse tree`. On a
reduce, the body is popped, a new tree node takes the popped nodes as children, and the
goto column of the state now on top gives the state to push.

All of this is the real construction and the real parser. The grammars have three to six
rules, every symbol is one character, and no rule has an empty body, which keeps the
FOLLOW computation short.

## Why it works

The state on top of the stack summarises everything below it: it is the set of items
consistent with what has been read. So the decision needs only that state and one token of
lookahead. A reduction is always the last step of a rightmost derivation, undone; the
parser never has to back up, because the table has at most one action per cell.

- **precedence**: `x+x*x`. After `x+x` the stack holds `E+T` and the state contains both
  `E→E+T·` and `T→T·*F`. The next token is `*`. FOLLOW(E) is `+` and the end marker, not
  `*`, so the cell says shift. The product is reduced first and becomes one operand of the
  sum: the grammar's layering into `E`, `T` and `F` is what gives `*` its precedence.
- **brackets**: `(x+x)*x`, with the rule `F→(E)`. Twelve states instead of nine. Inside the
  bracket the parser builds a whole `E` while `(` waits on the stack, then `)` completes an
  `F`.
- **syntax-error**: `x+*x`. After `x+` the state expects the start of a `T`, and the row has
  an entry only under `x`. The parser stops at the third token and reports what it found
  and what the row would have accepted. Nothing after the error is read.
- **conflict**: `E→E+E | E*E | x`. In the state with `E→E+E·` and `E→E·+E`, on `+`, the
  table wants both to reduce and to shift. The grammar is ambiguous (`x+x*x` has two
  trees), so no table can be right. The conflicts are found while the table is built,
  before any input, and no parse is attempted.

## Cost

Parsing is linear: each token is shifted once, and each reduce builds one tree node. The
table has one row per state and one column per symbol. The number of states is small for
practical grammars, a few hundred to a few thousand for a programming language, though
exponential in contrived cases. Building it costs a closure computation per state.

## Pitfalls

- **A conflict is a property of the grammar and the method.** Some unambiguous grammars
  still conflict in SLR(1), because FOLLOW is too coarse: it ignores the state. LALR(1) and
  canonical LR(1) compute lookaheads per state and accept more grammars.
- **Left recursion is welcome here.** `E→E+T` loops forever in a recursive descent parser
  and is the natural form for LR, giving left-associative trees for free.
- **Error messages need work.** "Expected x" comes straight from the table. Reporting
  something a programmer can use, and carrying on to find the next error, takes extra
  design. SLR may also do a few reductions before it notices an error, though it never
  shifts a wrong token.
- **Resolving conflicts by decree.** Generators let you declare `*` above `+` to settle
  shift-reduce conflicts in an ambiguous grammar. It works, and it hides real ambiguities
  just as readily.
- **Toy scale.** Real tokens come from a lexer, and real grammars have empty rules, which
  FOLLOW must then see through.

## In practice

LR parsing was introduced by Donald Knuth in 1965 and made practical by Frank DeRemer's SLR
and LALR tables. The generators yacc and bison turned it into the standard way to build a
compiler front end for decades, and many languages and data formats are still parsed by
generated LR tables. Incremental parsers in code editors use the generalised form, GLR,
which follows both sides of a conflict in parallel.
[Recursive descent parsing](../../strings/recursive-descent-parsing/) is the top-down
alternative written by hand: one function per rule, easy to read and to give good error
messages, but unable to handle left recursion directly.
[Earley parser](../../strings/earley-parser/) uses the same dotted items but keeps every
possibility at run time instead of compiling them into a table, so it accepts any grammar,
ambiguous ones included, at up to cubic cost.
