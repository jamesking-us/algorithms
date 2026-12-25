## The idea

A string of parentheses is balanced when every `(` is closed by a later `)` and no `)` comes
before the `(` it closes. The task is to list every balanced string with `n` pairs.

Build the string one bracket at a time and keep two counts: how many brackets have been
opened and how many closed. Two rules decide what may come next:

- `(` may be added while fewer than `n` have been opened;
- `)` may be added while fewer have been closed than opened.

Try `(` first, then `)`. After exploring everything that follows a bracket, take it off again
and try the other one. This is backtracking.

The **prefix** text is the string being built, edited in place: a bracket is appended on the
way down and removed on the way back. The **choices** tree records every prefix tried: a `(`
goes to the left of its parent and a `)` to the right, so each path from the top spells a
prefix. The call stack holds one `generate(open, close)` frame per bracket. When the prefix
reaches length `2n` the leaf turns green and `found` goes up by one. In **Three pairs** the
leaves, from left to right, spell `((()))`, `(()())`, `(())()`, `()(())` and `()()()`.

## Why it works

The two rules keep one invariant: in every prefix, `close ≤ open ≤ n`. A string of length `2n`
with that property has `open = close = n`, and no `)` was ever added without an unmatched `(`
before it, so it is balanced. Conversely, every balanced string satisfies the rules at every
step, so the search reaches all of them. Trying `(` before `)` lists them in lexicographic
order.

More than that: every prefix that satisfies the invariant can be completed (close everything
that is open, then add `()` pairs). So the search never meets a dead end. Every leaf of the
tree in **Two pairs**, **Three pairs** and **Four pairs** is green.

**Three pairs, checking only at the end** replaces the second rule with "while fewer than `n`
have been closed" and checks each finished string by reading it. Now prefixes like `)` are
explored, 15 of the 20 leaves turn out unbalanced and are ruled out, and the tree has 69 nodes
instead of 22. Checking early is what makes backtracking efficient.

## Cost

The number of balanced strings is the Catalan number `Cₙ = (2n)! / (n! (n + 1)!)`: 1, 2, 5,
14, 42, 132 for `n` = 1 to 6. It grows roughly like `4ⁿ / n^1.5`. Since there are no dead
ends, the tree has at most `2n + 1` nodes per leaf, and copying out each string costs `2n`, so
the total is `O(n · Cₙ)`: proportional to the size of the output, which no method can beat.
**Four pairs** builds 64 nodes for 14 strings.

The stack and the prefix need `O(n)` memory beyond the output.

## Pitfalls

- **Generating all `2²ⁿ` strings and filtering.** That is 256 strings for `n = 4`, against 14
  answers, and the gap widens exponentially.
- **Forgetting to undo.** The bracket must come off the prefix after the recursive call, or
  the next branch starts from the wrong string. A language with immutable strings can pass
  `prefix + "("` instead, at the cost of a copy per call.
- **Using `close < n` as the second rule.** It produces unbalanced strings, as the
  unpruned input shows.
- **Counting rather than listing.** If only the number is needed, compute `Cₙ` directly
  or with the recurrence `Cₙ₊₁ = Σ Cᵢ Cₙ₋ᵢ`, in polynomial time.

## In practice

The same two-counter rule generates other Catalan families: binary trees with `n` nodes, ways
to triangulate a polygon, monotone lattice paths that stay below the diagonal. The open/close
invariant is also how a parser checks brackets with a counter instead of a stack when there is
only one kind of bracket. And "prune as soon as a prefix cannot be completed" is the general
lesson of backtracking, used in N-Queens, Sudoku and constraint solvers.
