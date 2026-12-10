## The idea

A wildcard pattern, or glob, is the kind of pattern a shell uses in `*.txt`: `?` stands for
exactly one character, `*` for any run of characters including none, and every other
character for itself. The question is whether the pattern matches the **whole** text. Two
methods are on screen, chosen by the input.

**The table.** Row `i`, column `j` of the table `matches` holds 1 if the first `i`
characters of the pattern match the first `j` characters of the text, and 0 if not. The
empty pattern matches only the empty text, so row 0 is 1 and then 0s. Each later row is
filled from the row above and the cell to the left:

- a letter or `?` in the pattern must consume the text character of this column, so the
  cell copies its upper-left neighbour if the characters match, and is 0 otherwise;
- a `*` either matches nothing, so the cell copies the cell above, or takes one more
  character than it did one column to the left, so it copies the cell to its left.

The answer is the bottom-right cell. When it is 1, the path marked back from it shows one way
the pattern lines up: text characters coloured *Matched* are taken by a letter or a `?`,
those coloured *Swallowed by \** by a star. In **Table: \*a\*b matches adceb** the first `*`
takes nothing, `a` takes `a`, the second `*` swallows `dce` and `b` takes `b`.

**One pass.** Two pointers move through the text (`i`) and the pattern (`j`). Matching
characters advance both. A `*` is first tried on nothing: the pointer `star` remembers where
it is, and `j` moves past it. When characters disagree, the algorithm backs up: the last `*`
swallows one more character (the range `star span` on the text grows), `i` returns to just after
what it swallowed, and `j` to just after the `*`. If there is no `*` to fall back on, the
match fails. At the end of the text any `*`s left in the pattern match nothing.

## Why it works

The table is a dynamic program over prefixes. Every way of matching `pattern[0..i)` against
`text[0..j)` ends in one of the cases above, and each case reduces to a smaller prefix whose
answer is already in the table. Filling row by row, left to right, guarantees those cells are
ready.

The one-pass method looks greedy, yet it is exact, and the reason is that only the **last**
`*` ever needs to change. Suppose the pattern so far is matched with stars placed as early as
possible, and a later piece fails. Giving an earlier `*` more characters cannot help: whatever
the earlier star takes, the stretch of pattern between it and the last star still has to match
somewhere, and the earliest place it fits is already the one in use. The last star can absorb
any extra characters the earlier one would have taken. So the algorithm only ever moves the
end of the last star, one character at a time, and a new `*` makes the earlier one final; the
range `star span` restarts there.

**One pass: \*sip\*i matches mississippi after backing up to a \*** shows the backing up: the
first `*` swallows `m`, `i`, `s`, … as attempts at `sip` start and fail, until `sip` is found
at position 6. Then the second `*` takes over, swallows `p`, and the final `i` matches.

## Cost

| Method | Time | Space |
|---|---|---|
| Table | O(n·m) always | O(n·m), or O(n) keeping two rows |
| One pass | O(n) without backing up, O(n·m) in the worst case | O(1) |

Here n is the length of the text and m that of the pattern. The table does the same work
whatever the input: **Table: a\*c?f does not match abcdef** fills all 42 cells before the
bottom-right 0 says no.

The one-pass method is usually close to linear: backing up only re-reads the stretch since
the last star. The bad case is a long run that almost matches the piece after the star again
and again. In **One pass: \*aaab against aaaaaaaa, the worst case, backs up again and again**
each attempt reads `aaa` before failing, and the star moves on by one character each time:
23 comparisons for 8 characters of text, against 15 for the 11 characters of `mississippi`.

## Pitfalls

- **Matching a substring instead of the whole text.** A glob is anchored at both ends: `a*`
  does not match `ba`. The table's corner and the pass's `j == m` check enforce this.
- **Forgetting trailing stars.** When the text runs out, `*`s left in the pattern match
  nothing; without that loop `abc*` would not match `abc`.
- **Backing up to the first star.** Only the last star needs to move. Backing up further is
  still correct but can be exponential, as in backtracking regular expression engines.
- **Treating `*` as a regular expression star.** In a glob `*` stands alone; in a regular
  expression it repeats the item before it. `a*` means "a then anything" here and "any number
  of a" there.
- **Runs of stars.** `**` behaves like `*`. Both methods handle it, but code that assumes a
  letter follows each star can read past the end of the pattern.

## In practice

Shells expand globs in file names, `.gitignore` and `rsync` filters use them, and SQL's `LIKE`
is the same idea with `_` and `%`. Fast matchers use the one-pass method with a single
remembered star (Go's `path.Match` works piece by piece between stars in the same spirit),
because it needs no memory and is quick on real patterns. Matchers that instead back up to
every star by recursion have been found to take exponential time on patterns such as
`a*a*a*a*b`, a known source of denial-of-service bugs. The table is the method to reach
for when the matching has to be explained or extended, for instance to count the ways a
pattern matches or to combine wildcards with costs, as in approximate matching.

Glob dialects add character classes such as `[a-z]` and, in paths, `**` for any number of
directories, where `*` stops at `/`. Those change what a single step may consume, not the
structure of either algorithm.
