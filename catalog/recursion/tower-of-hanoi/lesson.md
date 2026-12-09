## The idea

Three pegs, and a tower of discs on the first, each disc smaller than the one beneath it.
Move the whole tower to the last peg. Only one disc moves at a time, only the top disc of a
peg can move, and a disc may never rest on a smaller one.

The trick is to stop thinking about single discs. To move a tower of n discs from A to C:

1. move the n − 1 smaller discs out of the way, from A to the spare peg B;
2. move the largest disc from A to C;
3. move the n − 1 smaller discs from B onto it.

Steps 1 and 3 are the same puzzle with one disc fewer, and with the pegs playing different
parts. So the function calls itself for them. A tower of no discs needs no moves, which is
where the calls stop.

On screen each disc carries its size. The call stack beside the pegs shows which towers
are being moved at the moment: the call at the bottom is the whole job, and each call above
it is a smaller job that the one below is waiting for. In **Three discs: 7 moves**, watch
the stack when disc 3 makes its single move: only the first call is open, and it is half
way through.

## Why it works

Suppose the function moves any tower of n − 1 discs correctly. Then for n discs:

- Step 1 is legal because the n − 1 smaller discs can go anywhere: every disc they could
  land on is larger. The largest disc just lies at the bottom and is never in their way.
- Step 2 is legal because peg C then holds nothing that is smaller than the largest disc.
- Step 3 is legal for the same reason as step 1.

A tower of 0 discs is moved correctly by doing nothing, so by induction every tower is.

It is also the shortest way. The largest disc has to move at least once, and at that
moment all the other discs must be stacked on the one peg that is neither its source nor
its target. Getting them there takes at least the best number of moves for n − 1 discs,
and bringing them back takes as many again.

## Cost

Let M(n) be the number of moves. From the three steps, M(n) = 2 · M(n − 1) + 1 and
M(0) = 0, which gives M(n) = 2ⁿ − 1.

| Discs | Moves |
|---|---|
| 3 | 7 |
| 4 | 15 |
| 5 | 31 |
| 6 | 63 |
| 10 | 1,023 |
| 64 | 18,446,744,073,709,551,615 |

Each extra disc doubles the work: compare the inputs from **Two discs** to **Six discs**.
At one move a second, 64 discs would take about 585 billion years.

The call stack never grows beyond n frames, because each call waits for a tower one disc
smaller. The time is exponential but the memory is small.

## Pitfalls

- **Mixing up the pegs.** In step 1 the target is the spare peg and the spare is the old
  target; in step 3 the source is the spare peg. Naming the parameters by role (source,
  target, spare) instead of A, B, C keeps this straight.
- **Forgetting the base case**, or putting it at one disc and then mishandling zero.
- **Trying to trace it all in your head.** The point of the recursion is that you do not
  have to. Check the three steps, trust the smaller call.
- **Expecting a faster algorithm.** 2ⁿ − 1 moves is a property of the puzzle, not of this
  solution. No program can do better, because the answer itself is that long.

## In practice

Nobody needs towers moved, but the shape of this solution is everywhere: solve a problem
by solving smaller copies of it, and prove it correct by induction on the size. The same
recurrence, T(n) = 2T(n − 1) + 1, appears when counting the nodes of a full binary tree,
and the moves of the smallest disc follow the same pattern as the lowest bit of a binary
counter. Rotation schemes for backups are named after the puzzle for that reason. It is
also the standard first example of a problem whose output is exponentially long, which is
a different thing from a problem that is merely hard to solve.
