## The idea

A regular expression describes a set of strings. The obvious way to test a text against it
is to try one way of matching, and to go back and try another when that fails. Ken
Thompson's method, from 1968, never goes back. It turns the expression into a small
machine, a nondeterministic finite automaton or **NFA**, and reads the text once while
keeping track of every state the machine could be in.

**Building the machine.** The expression is at the top of the screen. It is parsed into a
tree, and the machine is put together from the leaves upwards, one piece per node. A tile
of the expression is coloured when its state is made. Every character and every operator
gets exactly one state; parentheses only group and get none.

- A character becomes a state that reads that character and then moves along its arrow.
- Two pieces in sequence are joined: the loose arrows of the first now point to the start
  of the second.
- `x|y` becomes a **split state** with an arrow to each side. A split state reads nothing;
  the machine passes through it at once, along both arrows.
- `x?` is a split state with one arrow into `x` and one past it.
- `x*` is the same, except that the arrows leaving `x` come back to the split state.
- `x+` puts `x` first: its arrows lead to a split state that goes back into `x` or onward.

Finally all the loose arrows are pointed at one accepting state, labelled `ok`.

The drawing puts no labels on arrows, so the letter is written in the state the arrow
leaves: a node labelled `a` is a state waiting to read an `a`. A node labelled `|`, `*`,
`+` or `?` is the split state made for that operator. States run left to right in the
order the text meets them, the two sides of an alternation are above one another, and the
split state of a repetition sits under the piece it repeats.

**Running it.** Pointer `i` moves along the text. The states the machine could be in are
coloured as being examined, and `active` counts them. To read a character, every active
state that is waiting for that character follows its arrow. If the arrow leads to a split
state, both of its arrows are followed too, and so on, until letter states or `ok` are
reached: those are coloured as discovered, and become the new set. The text matches if
`ok` is in the set when the text ends. This is a match of the whole text, not a search
inside it.

In **a(b|c)\*d on "abcbd": a match**, after the `a` the set is `b`, `c` and `d`: the
machine does not know whether the loop will run again, so it keeps all three. It never
has to decide. Each character settles the question for the one before it.

## Why it works

After `i` characters, the set holds exactly the states at which some path through the
machine is waiting, having read those `i` characters. It holds this at the start, where
the paths are those that leave the start state through split states only. One step
extends every such path by one character where it can and drops it where it cannot, so
the claim carries over to `i + 1`.

The text matches the expression when some path reads all of it and arrives at `ok`, which
is the same as `ok` being in the final set. A backtracking matcher walks those same paths
one at a time. The set forgets which path led to a state, and that is the whole saving:
two paths that reach the same state at the same position have the same future, and need
to be followed only once.

Because a set cannot hold a state twice, it never has more members than the machine has
states. In **(a|b)\*abb: several states at once** the set stays at three or four states
however long the text is.

## Cost

Write m for the length of the expression and n for the length of the text.

| | Time | Memory |
|---|---|---|
| Building the machine | O(m) | at most m + 1 states, two arrows each |
| Reading one character | O(m): each state is entered at most once | two lists of at most m states |
| The whole match | O(m·n) | O(m) |

| Input | States | Largest set |
|---|---|---|
| **a(b\|c)\*d on "abcbd": a match** | 7 | 3 |
| **(a\|b)\*abb: several states at once** | 8 | 4 |
| **a?a?a?aaa on "aaa": where backtracking explodes** | 10 | 4 |
| **b(an)+a on "banana": one or more** | 6 | 2 |

The third row is the standard example against backtracking. To match `aaa`, all three
optional `a`s must be skipped. A matcher that tries "take it" before "skip it" works
through every combination of the three choices before it finds that one: 2³ attempts
here, and 2ⁿ for n optional `a`s followed by n required ones. At n = 30 that is a billion
attempts for a text of thirty characters. Here the set never has more than four states,
and for general n never more than n + 1: the work grows as n², not as 2ⁿ.

## Pitfalls

- **Loops that read nothing.** In `(a*)*` a split state leads back to itself without
  reading a character. Passing through split states must remember which states it has
  already visited in this step, as `seen` does, or it never returns.
- **Forgetting the first set.** The start state may be a split state. The set before any
  character is read is everything reachable from it for free; without that, `a*` does not
  match the empty text.
- **Adding a state twice.** The guarantee of at most m states per step depends on the set
  being a set.
- **Matching the whole text when a search was meant, or the reverse.** To search, add the
  start state to the set again before every character, and report as soon as `ok` appears.
- **Stopping at the first dead end.** An empty set means no text with this beginning can
  match, and it is right to stop, as **a(b|c)\*d on "abcad": every state dies** does. A
  set that merely lacks `ok` is not a failure until the text has ended.

## In practice

Textbooks usually draw Thompson's construction with two states per character and extra
arrows that read nothing to join the pieces. The version here, with one state per
character and operator, is the one in Thompson's paper and in most implementations; it is
the same machine with the pass-through states removed.

Engines built this way guarantee time linear in the text: RE2, the regular expression
packages of Go and Rust, and the classic `grep` and `awk`. Most go one step further and
remember each set of states they have met as a single state of a deterministic automaton,
built as it is needed, so that a character seen in a familiar situation costs one table
lookup.

The engines in Perl, Python, Java, JavaScript and PCRE backtrack instead. That lets them
offer backreferences and lookaround, which no finite automaton can express, and it leaves
them open to expressions like the one above. Submitting such an expression, or a text
chosen to trigger one, is a known way to stall a server.

A practical matcher needs more than this one has: character classes, anchors, counted
repetition, and the positions of parenthesised groups. The last is done by carrying the
group positions along with each state in the set, which keeps the same bound.
