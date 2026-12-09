## The idea

The direct way to match a regular expression is to treat every operator as a choice and
to try the choices one at a time. If a choice leads to a dead end, go back to the last
choice made and try its next option. This is **backtracking**, and it is how the regular
expression engines of Perl, Python, Java, JavaScript and PCRE work.

The matcher here handles characters, `.` (any character) and the repetitions `?`, `*` and
`+`, each applied to the single character before it. It matches the whole text. The
central function is `match(r, i)`: does the expression from position `r` on match the
text from position `i` on?

- At the end of the expression, the answer is whether the text has ended too.
- A plain character must equal the text's character; then `match(r+1, i+1)`.
- `x?` first tries to take one `x`, and if the rest fails, tries taking none.
- `x*` and `x+` are **greedy**. They first count how many `x`s are ahead, take them all,
  and try the rest. If the rest fails, they give one back and try again, down to zero
  for `*` or one for `+`.

On the screen, the expression and the text each have a pointer: `r` and `i`. The call
stack shows the chain of `match` calls, each a choice that is still open. A repetition
shows what it has taken as a range of the text named after it, such as `.+ at 1`. The
range shrinks as the repetition gives characters back. `calls` counts every call; it is
the measure of the work done.

## Why it works

Each call tries every option at its position, in a fixed order, and each option is
checked by a recursive call on a shorter remainder of the expression. If any way of
matching exists, the search finds it, because it tries every combination of choices until
one works. In **ab\*c on "abbbc": b\* takes every b** the first combination works: `b*`
takes three `b`s, the `c` matches, and the search ends after 4 calls.

When the first guess is wrong, the search goes back. In
**b.+na on "banana": .+ takes too much and gives it back** the `.+` takes all five
characters after the `b`, leaving nothing for `na`. It gives one back, and `na` fails
against `a`; it gives back another, and `na` matches the last two letters. The range
`.+ at 1` shrinks from five letters to three, and the match takes 7 calls.

The trouble is what happens when nothing works, or when the only thing that works is the
last thing tried. In **a?a?a?aaa on "aaa": every combination is tried** the three `a?`s
each try "take" first. With all three taking, nothing is left for `aaa`; the search must
eventually skip all three. It goes through the combinations of take and skip, 2³ of them,
before it reaches the one that works: 27 calls for a text of three letters. The call
stack reaches seven calls deep and comes back many times.

`a*a*b` against `aaaa` is the same story with a polynomial count. In
**a\*a\*b on "aaaa": every split fails** there is no `b`, so no match can exist, but the
matcher only finds that out by trying every way of splitting the `a`s between the two
stars: 21 calls.

## Cost

Write m for the length of the expression and n for the length of the text.

| | Time | Memory |
|---|---|---|
| Best case: no repetition gives anything back | O(m + n) | O(m + n) for the calls |
| `k` stars in a row, no match | O(n^k) | O(m + n) |
| Worst case, such as `a?ⁿaⁿ` | O(2ⁿ) | O(m + n) |

The calls for `a?` repeated n times, then `a` n times, on n `a`s, and for `a*a*b` on n
`a`s:

| n | `a?ⁿaⁿ` | `a*a*b` |
|---|---|---|
| 3 | 27 | 15 |
| 5 | 143 | 28 |
| 10 | 7,167 | 78 |
| 20 | 12,582,911 | 253 |

The first column doubles with each extra letter. At n = 30 it is more than ten billion
calls, for a pattern of ninety characters and a text of thirty. The second grows as n²,
which is slow on a long text but not catastrophic. Expressions such as `(a+)+b` and
`(a|aa)*b`, which nest repetitions, are exponential in the same way.

Compare **a?a?a?aaa on "aaa": where backtracking explodes** in strings/thompson-nfa. The
NFA simulation reads the text once, following all the choices at the same time. Its set of
states never holds more than n + 1 states, so its work grows as n², whatever the text.

## Pitfalls

- **Nested or adjacent repetitions of the same thing.** `(a+)+`, `(a|a)*`, `a*a*` and
  `.*.*=.*` let the engine split the same text in many ways. If the overall match fails,
  every split is tried.
- **Testing only on inputs that match.** The slow case is usually a near miss: a long
  run of characters that almost fit, then one that does not. The matching inputs above
  are fast; the cost shows on failure or late success.
- **Greedy versus lazy.** Lazy repetitions, written `*?` in most engines, try fewest
  first. That changes which match is found and how fast, not how many combinations a
  failing match must try.
- **Search instead of match.** A search tries a match at every start position, which
  multiplies the cost by n again.
- **Deep recursion.** Each character taken adds a call. Engines that recurse can
  overflow the stack on long texts; most keep an explicit stack instead.

## In practice

Backtracking survives because it supports features no finite automaton can:
backreferences such as `(a+)b\1`, which require the same text twice, and lookaround.
Matching with backreferences is NP-complete in general, so some exponential cases cannot
be avoided once they are allowed.

Slow backtracking has caused real outages. A quadratic case, a trim expression meeting
twenty thousand spaces, took down Stack Overflow in 2016, and an expression containing
`.*(?:.*=.*)` in a firewall rule took down Cloudflare's network in 2019. An attacker who
controls the text, or the expression, can stall a server this way: the attack is called
ReDoS.

The remedies are to use an engine with guaranteed linear time, such as RE2, Go's
`regexp` or Rust's `regex`, when backreferences are not needed; to set a time limit on
the match, as .NET allows; or to write expressions whose repetitions cannot overlap,
using possessive quantifiers or atomic groups, which never give back what they have
taken.
