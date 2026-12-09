## The idea

A grammar says which strings are expressions and how they are put together. This one
covers single digits, `+`, `-`, `*` and parentheses:

```
expr   = term { ("+" | "-") term }
term   = factor { "*" factor }
factor = digit | "(" expr ")"
```

Braces mean "any number of times". An `expr` is a sum of terms, a `term` is a product of
factors, and a `factor` is a digit or a whole `expr` in parentheses.

A recursive descent parser turns each rule into a function with the same name. Where the
rule names another rule, the function calls the other function. Where the rule names a
character, the function checks that the next character is that one and moves past it.
Where the rule has a choice or a repetition, the function looks at the next character,
without moving past it, to decide.

On the screen, pointer `pos` marks the next character of the input; a character turns
green when it is consumed. The call stack shows the functions that are running, with the
position at which each began. The parse tree grows with the calls. Each call adds a node
for its rule under the node of its caller, coloured while it runs, and each consumed
character becomes a leaf. When a call returns, its node turns green and shows its value,
`=7` for example: the parser evaluates the expression as it goes.

## Why it works

The grammar encodes precedence by its layers. A `term` cannot contain a `+` outside
parentheses, so in **1+2\*3: term binds the \* first** the `2*3` is gathered into one
`term` before `expr` sees the `+`. The tree shows it: `expr` has two `term` children, and
the second one has the `*` and two `factor`s under it. The value is 7, not 9.

Parentheses need no special rule. `factor` accepts `"(" expr ")"`, so a parenthesised
expression is a factor like any digit and binds as tightly as one. In
**(1+2)\*3: a factor that holds a whole expr** the call stack is six deep at its deepest
(`expr`, `term`, `factor`, `expr`, `term`, `factor`): the recursion in the code follows
the nesting in the text.

Left associativity comes from the loop. `expr` reads its first term and then, while the
next character is `+` or `-`, reads another term and combines it with the value so far.
In **9-4-2: a loop keeps - grouping to the left** the three terms hang side by side under
one `expr` node, and the value is `(9-4)-2 = 3`. Writing the rule as
`expr = term "-" expr` instead would give `9-(4-2) = 7`.

Every decision is made by looking at one character. This grammar is LL(1): at each point,
the next character alone says which alternative applies. That is why the parser never
has to go back, and why it runs in time proportional to the input.

When the next character fits no alternative, the parser knows exactly what it expected.
In **2\*(3+4: a missing ) is found where it is due** the inner `expr` returns 7 at the end
of the input. `factor` then requires a `)`, and finds nothing. The error names position 6
and the missing `)`. At that moment the call stack holds the three calls still waiting
for their ends: `expr`, `term` and the `factor` that opened the parenthesis. None of them
can finish, so they fail in turn, innermost first, and are marked as failed.

## Cost

Write n for the length of the input.

| | Time | Memory |
|---|---|---|
| Parsing | O(n): each character is consumed once, with at most three calls per character | O(d) for the calls, where d is the nesting depth; O(n) for the tree |

On the inputs here:

| Input | Value | Deepest call stack | Tree nodes |
|---|---|---|---|
| **1+2\*3: term binds the \* first** | 7 | 3 | 11 |
| **(1+2)\*3: a factor that holds a whole expr** | 9 | 6 | 16 |
| **9-4-2: a loop keeps - grouping to the left** | 3 | 3 | 12 |
| **2\*(3+4: a missing ) is found where it is due** | error at 6 | 6 | 15 |

The tree has many more nodes than the input has characters: `1+2*3` has five characters
and eleven nodes. Each level of the grammar adds a node even when it has only one child.
A compiler usually builds an abstract syntax tree instead, with one node per operator and
operand, and drops the single-child chains.

## Pitfalls

- **Left recursion.** The natural rule `expr = expr "+" term` makes `expr` call itself
  before consuming anything, and it never returns. Rewrite it as a loop, as here.
- **Right recursion for left-associative operators.** `expr = term "-" expr` terminates
  but groups the wrong way, as shown above.
- **Not checking the end.** After `expr` returns, the parser must check that the input is
  used up, or `1+2)` is accepted as `1+2` with junk after it.
- **Unhelpful errors.** Failing with "syntax error" loses the information the parser has.
  Report the position and the list of what would have been accepted there.
- **Deep nesting.** Each `(` costs three calls. An input of a hundred thousand `(`s can
  overflow the call stack. Production parsers limit the depth or use an explicit stack.

## In practice

Recursive descent is how most hand-written parsers work, including those of GCC and
Clang for C and C++, of Go, of the TypeScript and Rust compilers, and of most JSON
libraries. It is simple to write, easy to debug because the call stack mirrors the
grammar, and good at error messages, because each function knows what it expected.

Expression grammars with many precedence levels are often handled by precedence
climbing or a Pratt parser inside a recursive descent parser: one function with a table
of operators instead of one function per level. It is the shunting-yard algorithm
written with recursion.

Grammars that need more than one character of lookahead can be handled by looking
further ahead or by backtracking. Parser generators such as ANTLR produce recursive
descent parsers of this kind, while tools like yacc and Bison build table-driven LR
parsers, which accept left recursion directly.
