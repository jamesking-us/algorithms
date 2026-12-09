## The idea

Follow a linked list from its head. Either it ends, or some node links back to an earlier one
and the walk goes round forever. Which is it, and if there is a loop, where does it start and
how long is it? Floyd's answer uses two pointers and no extra memory.

The `tortoise` moves one node per step and the `hare` two. If the list ends, the hare reaches
the end first. If it loops, both end up going round the loop, the hare gains one node on the
tortoise every step, and it must land on the tortoise. The meeting node turns pink. Then the
tortoise goes back to `head`, both move one node at a time, and they meet again exactly at the
first node of the loop, marked as the target. A last walk round the loop measures its
`length`, marking the loop's nodes as it goes.

## Why it works

Say the list has a tail of `μ` nodes before the loop, and the loop has `λ` nodes.

**They meet.** After `μ` steps the tortoise enters the loop, and the hare is somewhere in it.
From then on the gap between them, counted along the loop, shrinks by one per step, so within
`λ` more steps it is zero.

**The second meeting is at the start of the loop.** At the first meeting the tortoise has taken
`k` steps and the hare `2k`. The hare is on the same node, so the extra `k` steps were whole
laps: `k` is a multiple of `λ`. Now one pointer walks from the head and the other from the
meeting point, which is `k` steps from the head. After `μ` steps the first reaches the start of
the loop; the second has then walked `k + μ` steps from the head in total, which is also the
start of the loop plus a whole number of laps. They arrive together, and not earlier, because
before that the first is still on the tail.

In **A tail of four, then a cycle of six**, they first meet after 6 steps (a multiple of 6), and
the second phase takes exactly 4 steps.

## Cost

Phase one takes fewer than `μ + λ` steps, phase two `μ` steps and phase three `λ` steps: `O(n)`
time for a list of `n` nodes, and `O(1)` extra memory. The obvious alternative, remembering
every node visited in a hash set, is just as fast but needs `O(n)` memory.

In **The whole list is a cycle**, `μ = 0`: the pointers meet at the head itself and the second
phase does nothing. **The last node points to itself** is a loop of length 1. In **No cycle: the
list ends**, the hare runs off the end after 4 steps.

## Pitfalls

- **Testing only the hare.** The hare jumps two nodes, so the loop must check both `hare` and
  `hare.next` before moving.
- **Comparing values instead of nodes.** Two nodes can hold the same number. The test is
  whether the two pointers refer to the same node.
- **Changing the start.** Some versions start the hare one node ahead. The first phase still
  works, but the second phase must then be adjusted, or it finds the wrong node.
- **Modifying the list while walking it.** The argument assumes every node's link stays fixed.

## In practice

The list here is a picture of any function iterated on a finite set: `x, f(x), f(f(x)), …` must
eventually repeat, and the sequence has the same shape of a tail and a loop. That is where
Floyd's method earns its keep. Pollard's rho method for factoring integers uses it to find a
repeated value modulo an unknown factor, it measures the period of pseudo-random number
generators, and it finds the duplicate in an array of `n + 1` numbers from `1..n` by treating
`i → a[i]` as the links. Brent's variant, which moves the tortoise in jumps of growing powers of
two, usually needs fewer steps.
