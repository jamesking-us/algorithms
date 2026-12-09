## The idea

The **expression** alternates the values `T` and `F` with the operators `&` (and), `|` (or) and
`^` (exclusive or). Without brackets it is ambiguous: `T|T&F` is true if the `|` is applied last
and false if the `&` is. The question is how many of the possible bracketings make the whole
expression true.

Every bracketing applies some operator last. That operator splits the operands into a left
stretch and a right stretch, each bracketed on its own. To count the true outcomes, it is
enough to know, for every stretch of operands, in how many ways it can come out true and in how
many ways false. Those are the two tables. Rows and columns are the operands, named by value
and position (`T1`, `F2`, …), and cell `(i, j)` of **true** counts the bracketings of operands
`i` to `j` that give true; **false** counts those that give false.

The diagonal is a single operand: 1 in the table of its own value, 0 in the other. Then the
tables are filled by length, as in matrix-chain multiplication. The `stretch` bar over the
expression shows the operands being combined. For each operator inside it, the operator is
read, and four cells flash: true and false for the left part, true and false for the right part.

## Why it works

Let the left part be true in `lt` ways and false in `lf`, the right part in `rt` and `rf`. Each
bracketing of the left can be paired with each bracketing of the right, so there are
`(lt + lf)(rt + rf)` pairs, and the operator decides which are true:

- `&` is true only when both are: `lt · rt` true, the rest false.
- `|` is false only when both are false: `lf · rf` false, the rest true.
- `^` is true when they differ: `lt · rf + lf · rt` true, `lt · rt + lf · rf` false.

Different last operators, or different bracketings of the parts, give different bracketings of
the whole, so adding over the operators counts each bracketing exactly once. Both parts are
shorter than the stretch, so their cells are already filled.

In **T|T&F^T: 4 of 5 bracketings** the top-right cell of **true** ends at 4 and of **false** at
1; together they make the 5 bracketings of four operands. In **T&T&F&T: never true** the `F`
sinks every bracketing. In **F|T^F&T|F** all 14 bracketings come out true.

## Cost

With `n` operands there are about `n²/2` stretches, and a stretch of length `L` tries `L − 1`
operators: **O(n³)** time and **O(n²)** space, the same shape as matrix-chain multiplication.

The counts themselves grow like the Catalan numbers (`C₅ = 42` bracketings for six operands;
`C₁₉` is already over 1.7 billion), so for long expressions the answer is usually asked modulo
a prime.

## Pitfalls

- **Keeping only the true table.** The `&`, `|` and `^` rules need to know how a part can be
  false too, so both counts must be carried.
- **Counting outcomes instead of bracketings.** The question is how many bracketings, not
  whether any bracketing works; a yes/no version is easier and needs only booleans.
- **The `^` case.** Exclusive or is true for the two mixed pairs and false for the two matching
  ones. Swapping them is a common slip.
- **Overflow.** Products of counts grow fast; use a modulus or wide integers.

## In practice

The problem is mostly a teaching example of interval dynamic programming: the same
split-at-every-point structure appears in matrix-chain multiplication, optimal binary search
trees, CYK parsing and counting the ways to evaluate an arithmetic expression. Keeping two
complementary tables (true and false here; minimum and maximum when the operators include
subtraction and multiplication) is the trick to remember.
