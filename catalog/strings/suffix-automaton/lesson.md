## The idea

The **suffix automaton** of a text is the smallest deterministic automaton that accepts
exactly the substrings of the text. Start at state 0 and follow the transitions labelled
with the letters of a string: if every letter has a transition, the string occurs in the
text; if one is missing, it does not. Checking a pattern of length m takes m steps,
however long the text.

A text of n characters has up to n(n+1)/2 substrings, yet its suffix automaton has at
most 2n − 1 states. The automaton is built online, one character at a time: after each
character, it is the automaton of the text read so far.

On the screen, the text has pointer `i` on the character being added and a range `read`
over the part already built in. The automaton is drawn as linked nodes: node `s` is state
`s`, and a link labelled `b` is the transition on `b`. The table `states` holds, for each
state, `len`, the length of the longest substring that ends there, and `link`, its
**suffix link**, which the drawing does not show. Pointer `last` is the state of the whole
text so far.

Adding a letter `x`:

1. Make a new state `cur` for the longer text, with `len` one more than `last`'s.
2. Walk from `last` along the suffix links with pointer `p`. Every state on the way that
   has no transition on `x` gets one, to `cur`: those are the suffixes that are new when
   followed by `x`.
3. If the walk falls off the start, `cur` links to state 0.
4. Otherwise `p` already has a transition on `x`, to a state `q`. If
   `len[q] = len[p] + 1`, `cur` links to `q`.
5. If not, `q` stands for some strings that end where the new letter does and some that
   do not. Split it: make a **clone** of `q`, with `q`'s transitions and link but
   `len[p] + 1`. Redirect the transitions on `x` that led to `q` along the rest of the walk
   to the clone, and link both `q` and `cur` to the clone.

## Why it works

Take any substring and the set of positions in the text where it ends. Substrings with the
same set of end positions behave the same way from then on: whatever letters follow one
of them in the text also follow the others. A state of the automaton is exactly one such
group. The strings in a group are suffixes of each other, and their lengths fill an
interval: from `len[link] + 1` up to `len`. The suffix link leads to the group of the
next shorter suffix, which ends in more places.

Adding a letter adds one end position. The new text, and those of its suffixes that never
occurred before, end only there: they form the group `cur`. The walk in step 2 finds
them. The first suffix that did occur before followed by `x`, found in step 4, is where
`cur`'s link must point. If its state `q` holds only strings of the right length, nothing
else changes. If `q` also holds longer strings, those do not end at the new position,
while the shorter ones now do: the group has broken in two, and the clone is the new half.

In **"aaaa": a chain, and no clone** every `a` after the first is case 4: the states form a line, and
each links to the one before it. In **"abab": a repeat that the transitions already hold**
the second `ab` adds two states and two transitions, and no clone: state 0 already reads
`a` into state 1, of the right length. In **"abcbc": two clones** the second `b` splits
state 2, which held `ab` and `b`: `b` now ends at position 3 too, while `ab` does not.
Clone 5 takes `b`. The final `c` does the same to state 3, which held `abc`, `bc` and `c`.

Each state stands for `len − len[link]` different substrings, and no substring is in two
states. Summing over the states counts the distinct substrings, which is what
`distinct substrings` shows at the end.

## Cost

Write n for the length of the text and σ for the size of the alphabet.

| | Time | Memory |
|---|---|---|
| Building, amortised over the text | O(n) with array transitions, O(n log σ) with sorted maps | at most 2n − 1 states and 3n − 4 transitions |
| Testing whether a pattern of length m occurs | O(m) | — |
| Counting the distinct substrings | O(number of states) | — |

On the inputs here:

| Input | States | Clones | Distinct substrings |
|---|---|---|---|
| **"aaaa": a chain, and no clone** | 5 | 0 | 4 |
| **"abab": a repeat that the transitions already hold** | 5 | 0 | 7 |
| **"abcbc": two clones** | 8 | 2 | 12 |
| **"banana": three clones and fifteen substrings** | 10 | 3 | 15 |

The walks in steps 2 and 5 can be long, but the depth of `last` in the tree of suffix
links can only grow by a small amount with each character, and every step of a walk
lowers it. That potential argument gives the O(n) total.

## Pitfalls

- **Forgetting to copy the clone's transitions.** The clone must read everything `q`
  reads, or substrings that pass through it are lost.
- **Stopping the redirection too early, or too late.** Only the transitions on `x` that
  lead to `q` are redirected. The walk stops at the first state whose transition on `x`
  leads elsewhere.
- **Sizing arrays at n states.** Clones push the count up to 2n − 1, and the table here
  has that many rows (for one character, two). The transitions can reach 3n − 4.
- **Marking only `last` as accepting.** The states of the suffixes of the text are `last`
  and everything along its suffix links, clones included. They turn green at the end of
  the run.
- **Overflow in the count.** The number of distinct substrings grows as n²/2, which
  passes 2³¹ for texts of about 65,000 characters.

## In practice

Blumer and others described the structure in 1985, as the directed acyclic word graph.
It answers the same questions as a suffix tree or a suffix array, often with less code:
whether a pattern occurs, how many times (by counting end positions along the suffix
links), the number of distinct substrings, and the longest common substring of two texts,
found by reading the second through the automaton of the first.

The suffix links form a tree, and that tree is the suffix tree of the reversed text. Many
string algorithms in competitive programming use the automaton for this reason: it gives
a suffix tree without the edge-splitting bookkeeping of Ukkonen's algorithm.

For large texts the memory matters. Each state holds a transition table and two
integers, and there can be 2n of them. Suffix arrays use a few bytes per character and are
the usual choice for indexing genomes and large document collections.
