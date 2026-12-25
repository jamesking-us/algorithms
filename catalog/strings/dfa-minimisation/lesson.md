## The idea

Two states of a deterministic automaton are **equivalent** if, from either one, exactly
the same strings lead to acceptance. Equivalent states can be merged without changing what
the automaton accepts. Merge every equivalent pair and drop the states no input reaches,
and the result is the **minimal DFA**: no automaton for the same language has fewer
states, and the minimal one is unique apart from the names of its states.

This topic uses Moore's algorithm, from 1956. It never asks directly whether two states
are equivalent. It starts with a rough partition of the states into **blocks** and splits
blocks until it cannot split any more.

The DFA is the graph on the left. Accepting states are purple, and an arrow from a state
to itself is written in its label: `1 ↺a` loops on `a`. The small number on each state is
its block. The table `blocks` has a row per state: its block, and then, for each letter,
the block that letter leads to.

1. Walk the arrows from the start state 0 to find the reachable states. The others turn
   grey and take no further part.
2. **Round 0:** two blocks, the non-accepting states and the accepting ones, numbered in
   the order their first state appears.
3. **Each round:** for every state and letter, look up the block of the state that letter
   leads to, and write it in the table. A state's row is now its **signature**: its own
   block, followed by the block each letter leads to. States with the same signature
   form one block of the next partition.
4. When a round leaves the number of blocks unchanged, stop. Each block becomes one state
   of the minimal DFA, drawn on the right, labelled with the states it merges.

## Why it works

After round k, two states are in the same block exactly when no string of length k or
less tells them apart, that is, leads one to acceptance and the other not. Round 0 is the
case k = 0: the empty string tells an accepting state from a non-accepting one. A string
of length k + 1 that tells s from t starts with some letter x and continues with a
string of length k that tells the states x leads to apart. So s and t must be split in
round k + 1 exactly when they were already apart, or some letter leads them to different
blocks: when their signatures differ.

Blocks are only ever split, never joined, so the number of blocks can only grow. If a
round splits nothing, the next round would compute the same signatures and split nothing
either: the partition has stopped changing, and states in the same block cannot be told
apart by any string. Every round that splits adds at least one block, and there are
never more than n blocks, so there are at most n − 1 rounds in all.

The minimal DFA is well defined because every state of a block has the same signature:
each letter leads all of them into the same block. That block's arrow on the letter is
the one any member's arrow gives.

In **(a|b)\*abb: three rounds, and two states merge** the input is the DFA that
strings/subset-construction builds for `(a|b)*abb`, with states 0 to 4 for A to E. Round 1
separates state 3, the only one whose `b` leads to the accepting state 4. Round 2
separates state 1, whose `b` leads to 3. Round 3 splits nothing. States 0 and 2 are left
together: both mean "no part of `abb` has just been read", and they become one state.

## Cost

Write n for the number of states and σ for the size of the alphabet.

| | Time | Memory |
|---|---|---|
| Finding the reachable states | O(n·σ) | O(n) |
| One round | O(n·σ) with hashing of signatures | O(n·σ) for the table |
| Moore's algorithm | O(n²·σ): at most n − 1 rounds | O(n·σ) |
| Hopcroft's algorithm | O(n·σ·log n) | O(n·σ) |

On the inputs here:

| Input | States | Reachable | Rounds | Minimal states |
|---|---|---|---|---|
| **(a\|b)\*abb: three rounds, and two states merge** | 5 | 5 | 3 | 4 |
| **An odd number of b's: two pairs merge, two states are never reached** | 6 | 4 | 1 | 2 |
| **Counting a's modulo 3: already minimal** | 3 | 3 | 2 | 3 |

The number of rounds is the length of the longest string needed to tell two states
apart, plus one round to see that nothing changes. In
**An odd number of b's: two pairs merge, two states are never reached** the four
reachable states count both letters, but only `b` matters: the first round finds that
nothing needs splitting. In **Counting a's modulo 3: already minimal** round 1 separates
states 1 and 2, and round 2 confirms that the three states are all different: the
algorithm proves that no smaller DFA exists.

## Pitfalls

- **Leaving out the state's own block.** The signature must start with the block the
  state is in now. Without it, two states that were already apart can be put together
  again because their letters happen to agree.
- **Keeping unreachable states.** They do not change what the automaton accepts, but
  refinement does not remove them: one that behaves like no reachable state survives as a
  useless block. Remove them first. In
  **An odd number of b's: two pairs merge, two states are never reached** states 4 and 5
  happen to behave like 0 and 2, but nothing guarantees that in general.
- **Partial DFAs.** The algorithm assumes every state has an arrow on every letter. A DFA
  with missing arrows, such as those strings/subset-construction builds, needs a dead
  state added first, which then forms a block of its own.
- **Comparing block numbers between rounds.** Blocks are renumbered in every round, so
  block 1 in one round need not be block 1 in the next. Compare the number of blocks,
  which only grows.
- **NFAs.** Merging equivalent states of an NFA does not give the smallest NFA. Finding
  that is PSPACE-hard.

## In practice

Lexer generators such as JFlex minimise the DFA they get from the subset construction,
which often removes many states. Hardware design tools minimise finite state machines the
same way before building them in logic.

Hopcroft's algorithm, from 1971, is the usual choice for large automata. It refines the
same partition, but it splits blocks using one block at a time and always skips the
larger half of a split, which bounds the work by n·σ·log n. Brzozowski's algorithm is
stranger: reverse the automaton, determinise it, reverse it again and determinise again.
It can be exponential, but is simple and often fast in practice.

Minimisation also decides whether two regular expressions describe the same language:
build both DFAs, minimise them, and compare the results up to renaming of states.
