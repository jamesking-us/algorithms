## The idea

A **nondeterministic** finite automaton, or NFA, may have several arrows with the same
letter out of one state, and arrows marked **ε** that it may follow without reading
anything. It accepts a string if some way of following the arrows reads the string and
ends in an accepting state. NFAs are easy to build from regular expressions, as
strings/thompson-nfa does, but running one means keeping track of all the states it
could be in.

A **deterministic** automaton, or DFA, has at most one arrow per letter out of each state
and no ε-arrows, so running it is one table lookup per letter. The subset construction,
due to Rabin and Scott in 1959, turns an NFA into a DFA that accepts the same strings. Each
DFA state is a **set** of NFA states: the set the NFA could be in after reading some
string.

The NFA is the graph on the left. Accepting states are purple, and an arrow from a state
to itself is written in the state's label: `0 ↺ab` loops on `a` and `b`. The DFA grows on
the right as linked nodes, named `A`, `B`, `C` in the order they are found; the variable
of the same name shows which NFA states each one stands for.

1. The start state `A` is the **ε-closure** of the NFA's start: the start and everything
   reachable from it along ε-arrows alone.
2. Take the next DFA state that has not been processed. Its NFA states light up. For each
   letter, shown as `letter`, follow every arrow with that letter out of any of them
   (the **move**), then take the ε-closure of the result. The states reached are coloured
   as discovered.
3. If that set has been seen before, the arrow leads to its DFA state. If not, it is a new
   DFA state, added to the end of the list. If the set is empty, there is no arrow.
4. Mark the state processed and go on, until every state found has been processed.
5. A DFA state accepts if any of its NFA states does.

## Why it works

After reading a string w, the DFA is in the state whose set is exactly the set of NFA
states that some path labelled w can reach. This holds for the empty string by step 1. If
it holds for w, then reading a letter x applies the move and closure, which produce
exactly the states reachable by a path labelled wx. The DFA accepts w if the set contains
an accepting state, which is when the NFA accepts w.

Only reachable sets are made. A set that no string leads to never appears, which is why
the construction works through a list of states found instead of all 2ⁿ subsets.

In **ab|ac: two branches become one state** the NFA must guess, at its first ε-arrows,
which branch it is on. The DFA does not guess: reading `a` from `A = {0,1,4}` leads to
`B = {2,5}`, which is in both branches at once. The next letter settles it.

In **(a|b)\*abb: Thompson's eleven states become five** the NFA is the one the Thompson
construction makes for `(a|b)*abb`. Every DFA state contains `{1,2,4,7}`, the states
waiting at the loop. The sets differ in how much of `abb` has just been read. `E`
contains the accepting state 10. This is the classic example from Aho, Sethi and Ullman,
and its five states are not the fewest possible: strings/dfa-minimisation takes the same
DFA and merges two of them.

## Cost

Write n for the number of NFA states, e for the number of arrows, and σ for the size of
the alphabet.

| | Time | Memory |
|---|---|---|
| One move and closure | O(n + e) | a set of at most n states |
| Looking up a set | O(n) with a hash of the sorted set | |
| The whole construction | O(D · σ · (n + e)) for D DFA states | O(D · n) for the sets, O(D · σ) for the arrows |
| D in the worst case | 2ⁿ | |

On the inputs here:

| Input | NFA states | DFA states |
|---|---|---|
| **ab\|ac: two branches become one state** | 7 | 4 |
| **(a\|b)\*abb: Thompson's eleven states become five** | 11 | 5 |
| **Third letter from the end is a: four states become eight** | 4 | 8 |

Usually the DFA is not much larger than the NFA, and often smaller. The worst case is
real, though. **Third letter from the end is a: four states become eight** shows it: the
NFA loops in state 0 and guesses when the third-last letter arrives. The DFA cannot guess,
so it must remember which of the last three letters were `a`s: eight possibilities, eight
states, and no DFA for this language has fewer. For "the n-th letter from the end is a"
the NFA has n + 1 states and the DFA 2ⁿ.

## Pitfalls

- **Forgetting the closure.** The closure is taken for the start state and after every
  move. Without it, states reached by ε-arrows are missed, and strings are rejected that
  should be accepted.
- **Comparing sets by their order of discovery.** `{0,2,3}` and `{0,3,2}` are the same
  state. Keep sets sorted, or as bit masks, before looking them up.
- **Building all 2ⁿ subsets.** Most are unreachable. Work from a list of sets found.
- **The empty set.** Here a move to the empty set gets no arrow, which leaves the DFA
  partial: a missing arrow means reject. A complete DFA adds one dead state, the empty
  set, with every letter leading back to itself.
- **Self-loops.** A DFA state can lead to itself, as `B` does on `a` in
  **(a|b)\*abb: Thompson's eleven states become five**. The drawing shows it as the note
  `↺a` on the node.

## In practice

Lexer generators such as lex and flex build one NFA from the regular expressions of all the
tokens and convert it with the subset construction. Some, such as JFlex, then minimise the
result; flex does not. The DFA they produce reads source code at one table lookup per
character.

Regular expression engines such as RE2, Rust's `regex` and GNU grep do the construction
lazily. A DFA state is built only when the match first needs it, and kept in a cache. Most
texts visit few sets, so this gives DFA speed without paying for states that never
appear. If the cache fills up too often, as it can on inputs like the third one here, the
engine clears it or falls back to simulating the NFA directly.

The same idea, a deterministic state standing for a set of nondeterministic ones, appears
elsewhere: in LR parser construction, where a state is a set of items, and in the
determinisation of automata for model checking.
