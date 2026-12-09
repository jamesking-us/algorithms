## The idea

People write arithmetic in **infix**: the operator stands between its operands, as in
`3+4*2`. To know what to do first, a reader needs precedence rules (`*` before `+`),
associativity rules (`8-3-2` means `(8-3)-2`) and parentheses. **Postfix**, or reverse
Polish notation, puts each operator after its operands: `3+4*2` becomes `342*+`. Postfix
needs none of those rules. Read it left to right; every operator applies to the two
values just before it.

Edsger Dijkstra's shunting-yard algorithm, from 1961, converts infix to postfix in one
pass. The expression is at the top of the screen, with pointer `i` on the character being
read. The output grows under it, letter for letter in the same columns where it can. The
linked list `operators` is a stack: `top` is the operator that arrived last, and each node
links to the one below it.

- A **digit** goes straight to the output and turns green.
- An **operator** may not go to the output yet: its right operand has not been read. It
  waits on the stack and is coloured yellow. Before it is pushed, every operator on the
  stack that binds at least as tightly is popped to the output, because those operators
  must be applied first.
- A **`(`** is pushed and blocks everything below it: nothing is ever popped past it.
- A **`)`** pops operators to the output until it reaches the matching `(`. Both
  parentheses are then marked as dropped. They have done their work, which was to
  stop the popping.
- At the end of the text, whatever is left on the stack is popped to the output.

The second half of the run evaluates the postfix. Pointer `i` moves along the output. A
digit is pushed on the stack `values`. An operator pops the two values on top, the right
operand first, and pushes the result. At the end exactly one value is left: `result`.

## Why it works

The rule for an operator `x` arriving is: pop while the top of the stack binds at least as
tightly as `x`. In **3+4\*2-1: \* before + and -**, when `*` arrives, the stack holds `+`,
which binds less tightly, so `*` is pushed on top of it. When `-` arrives, `*` is popped and
then `+`, and the output is `342*+`: the `*` was written before the `+`, so it is applied
first. Between two `(`s, the stack holds operators in order of increasing precedence
from bottom to top, with ties only between `^`s. Each binds more tightly than the one
below it, so top to bottom is the right order to write them out.

Associativity decides the tie when the top binds exactly as tightly as `x`. For a
left-associative operator the earlier one should be applied first, so it is popped. For
`^`, which is right-associative, the later one should be applied first, so the earlier one
stays on the stack. In **8-3-2+2^3^2: - groups left, ^ groups right** the output is
`83-2-232^^+`. The first `-` is written before the second, and the two `^`s come out
together at the end, the later one first.

Parentheses work because a `(` has the lowest precedence of all, 0 in the code, and is
never popped by an operator. Everything between the parentheses is converted as if it
were an expression on its own, on top of whatever is already waiting. In
**(1+2)\*(3+4): parentheses override precedence** each `+` is forced out by its `)`
before the `*` can be written, and the output is `12+34+*`.

The postfix is evaluated correctly because each operator's two operands are, by
construction, the two values computed just before it.

## Cost

Write n for the length of the expression.

| | Time | Memory |
|---|---|---|
| Conversion | O(n): each operator is pushed once and popped once | the stack, at most n operators |
| Evaluation | O(n): each value is pushed once and popped at most once | the stack, at most n values |

On the inputs here:

| Input | Postfix | Most operators waiting | Most values waiting |
|---|---|---|---|
| **3+4\*2-1: \* before + and -** | `342*+1-` | 2 | 3 |
| **(1+2)\*(3+4): parentheses override precedence** | `12+34+*` | 3 | 3 |
| **8-3-2+2^3^2: - groups left, ^ groups right** | `83-2-232^^+` | 3 | 4 |
| **3+4\*2\*(1-5)^2^3: every rule at once** | `342*15-23^^*+` | 4 | 5 |

The stack is deep when many operators must wait, which happens when precedence rises
from left to right, as in the last input, or with nested parentheses. An expression like
`1+2*3^4` keeps all its operators waiting until the end.

## Pitfalls

- **Getting the tie wrong.** Popping on "binds more tightly" instead of "at least as
  tightly" makes `8-3-2` mean `8-(3-2)`, which is 7 instead of 3. Popping on ties for `^`
  makes `2^3^2` mean `(2^3)^2`, which is 64 instead of 512.
- **Mismatched parentheses.** This version assumes the expression is well formed. A real
  one must report a `)` that finds no `(` below it, and a `(` still on the stack at the end.
- **Operand order.** The right operand is popped first. Swapping them is harmless for `+`
  and `*` and wrong for `-` and `^`: in the last input, `1-5` must give -4, not 4.
- **Unary minus.** `-3` and `2*-3` use `-` with one operand. The tokenizer has to tell it
  apart from subtraction, usually by what came before it, and give it its own symbol and
  precedence.
- **Overflow.** `2^3^4` is already 2⁸¹. The inputs here are chosen to stay small.

## In practice

The algorithm is the standard way to handle expressions in calculators, spreadsheet
formulas and small interpreters. Many compilers use its generalisation, operator
precedence parsing (or "precedence climbing" and Pratt parsing in recursive form), for
the expression part of the grammar, where writing one grammar rule per precedence level
would be tedious.

Stack machines evaluate postfix directly: the Java virtual machine, WebAssembly, the .NET
runtime and PostScript all take their instructions in this order. HP calculators made
users type postfix by hand.

Real tokens are longer than one character. The tokenizer reads multi-digit numbers,
names and function calls; a function name is pushed like a `(` and written to the output
when its closing parenthesis arrives. Building a tree instead of a string is the same
algorithm with a different output: when an operator is "written", it takes the two
trees on top of a stack of trees as its children.
