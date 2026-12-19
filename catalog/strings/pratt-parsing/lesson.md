## The idea

A grammar for arithmetic usually needs one rule per level of precedence: `expr` for `+` and `-`,
`term` for `*`, `factor` for `^`, and so on, as in
[recursive-descent parsing](../recursive-descent-parsing/). Adding an operator means adding a
level. **Pratt parsing** (top-down operator precedence) replaces the levels with numbers. Every
operator has a **left binding power**, how strongly it pulls on the operand to its left, and a
**right binding power**, the strength its right operand is parsed with. One function parses every
expression:

    expression(min_power):
        left = the operand that starts here: a number, a name, "-" expression(25), "(" expression(0) ")"
        while the next operator's left power >= min_power:
            take the operator
            right = expression(its right power)
            left = a node of operator, left and right
        return left

The table **binding powers** on screen holds the numbers: `+` and `-` are 10 and 11, `*` is 20 and
21, `^` is 31 and 30, a prefix minus parses its operand at 25, and a call `(` binds at 40 on its
left. The call stack shows each `expression` with its `min_power`; the **tree** grows as operators
take their operands; `token` marks the token being read in the **source**.

In **1 + 2 * 3 - 4** the outer call reads `1`, sees `+` (10 ≥ 0), and parses the right side with
`min_power` 11. That call reads `2`, sees `*` (20 ≥ 11), takes it, and parses `3` at 21. The `-`
that follows has left power 10, less than 21, so the innermost call returns `3`; less than 11 too,
so `2 * 3` goes back to the outer call, which builds `1 + (2 * 3)` and only then lets `-` take it
as its left operand. The captions point out each of these refusals.

The tree is then **compiled** in post-order to the bytecode of a **stack machine** (the table
**bytecode**): `push n` for a number, then the operands' code, then the instruction that combines
them. Running it pops operands off the **stack** and pushes results; whatever is left at the end
is the value.

## Why it works

The loop only lets an operator take `left` if it binds at least as tightly as the operator that
is waiting for `left` in the caller. So a tighter operator always captures the operand first,
which is precedence. Associativity comes from the gap between the two powers of one operator. For
`-` the right power 11 is higher than the left power 10: in `5 - 2 - 1` the second `-` (left 10)
cannot join the right operand being parsed at 11, so it waits and takes `5 - 2` as its left: left
to right. For `^` the right power 30 is lower than the left 31: in **2 ^ 3 ^ 2** the second `^`
(31 ≥ 30) joins the right operand, giving `2 ^ (3 ^ 2) = 512`. A prefix minus parses its operand at
25, between `*` and `^`, so `-4 ^ 2` is `-(4 ^ 2) = -16` while `-2 * 3` is `(-2) * 3`.

A function call needs no special rule either: `(` after an expression is an operator with left
power 40, which collects arguments separated by commas until `)`. Parentheses used for grouping
start a fresh `expression(0)`, so everything inside binds before anything outside.

The bytecode is correct because post-order puts every operand's code before the operation: when an
instruction runs, its operands are the top entries of the stack, the right one on top.

## Cost

| Input | Tokens | `expression` calls | Instructions | Result |
|---|---|---|---|---|
| **1 + 2 * 3 - 4: * binds tighter, - groups to the left** | 7 | 4 | 7 | 3 |
| **^ groups to the right, prefix minus binds looser than ^** | 10 | 6 | 10 | 528 |
| **Calls and parentheses: max(2, 3 * 4, 1) - (5 - 2) * 2** | 18 | 9 | 12 | 6 |

Every token is read once and every operator is compared with a binding power a constant number of
times, so parsing is O(n) for n tokens. The recursion is as deep as the expression is nested.
Compiling visits each node once; running the code is one step per instruction.

## Pitfalls

- **Equal powers.** If `*` had left and right power both 20, the loop's `>=` would let the second
  `*` of `2 * 3 * 4` join the right operand, and `*` would group to the right. A left-associative
  operator needs a right power above its left one.
- **Prefix and infix minus are different operators.** The same token has a prefix meaning (at the
  start of an expression) and an infix one (after an operand). Pratt's two tables, "null
  denotation" and "left denotation", keep them apart; mixing them up misparses `2 - -3`.
- **The power of a prefix operator.** Choosing 25 makes `-2 ^ 2` equal `-4`, as in mathematics and
  Python; choosing 35 would make it `4`, as some languages do. Decide on purpose.
- **Stopping tokens.** `)` and `,` have no binding power; the loop must stop at them, not fail.
- **Overflow.** The machine here uses 32-bit integers and has no check for a power that
  overflows; inputs are kept small.

## In practice

Vaughan Pratt described the method in 1973. It is how many hand-written parsers handle expressions:
the parsers of several JavaScript engines and of compilers such as Clang and rustc use precedence
climbing or Pratt's loop for binary operators, with recursive descent for statements around it.
Adding an operator is adding a row to the table.

[Shunting-yard](../shunting-yard/) does the same job without recursion: an explicit stack of
operators plays the part of the call stack here, and it emits postfix, the order the bytecode here
runs in. [LR parsing](../lr-parsing/) generates a table from a grammar and handles far more than
expressions. The stack machine is the same model as the bytecode of the JVM, of CPython and of
WebAssembly, which compile expressions in exactly this post-order.
