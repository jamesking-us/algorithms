## The idea

Minimax solves a game by searching forwards from the current position. **Retrograde analysis**
solves every position of a game at once by working **backwards from the end**. It suits games
whose positions can all be listed and whose moves can be reversed, and it copes with something
forward search handles badly: moves that lead back to positions seen before.

The game is a directed graph, `game`: each node is a position and each edge a move available to
the player whose turn it is there. Every position is labelled for the **player to move**:

- a position with **no move** is lost (the player to move cannot play), marked **Lost for the
  mover**;
- a position with a move to a lost position is **won**: that move leaves the opponent lost. The
  position is marked **Won for the mover** and the move **Winning move**;
- a position whose moves **all** lead to won positions is lost: whatever the player does, the
  opponent wins.

Each node shows a counter: the number of its moves not yet known to lead to a won position. It
starts at the node's number of moves. The `resolved` queue holds the positions that have just
been labelled. When a position comes off the queue, every position with a move into it is
inspected. If the dequeued position is lost, the predecessor is won at once. If it is won, the
predecessor loses one hopeful move: its counter drops by 1, and at 0 it is lost. Either way a
newly labelled position joins the queue.

When the queue empties, any position still unlabelled is a **draw**, marked **Draw**.

## Why it works

Labels are only ever given for a proven reason: a won position has a move to a position already
proven lost, and a lost position has had every one of its moves proven to reach a won position.
So by induction on the order in which labels are given, every label is correct, even though the
graph may have cycles.

Why is everything left a draw? An unlabelled position has no move to a lost position (or it
would have been labelled won), and its counter never reached 0, so it keeps a move to another
unlabelled position. A player can therefore always stay among the unlabelled positions, and the
opponent likewise, so neither can force the game to end: play can go on for ever. Because the
queue is first in, first out, positions are labelled in waves, roughly in order of how many
moves it takes to force their result, so the winning move recorded for a won position leads to
a quick win rather than an arbitrary one.

- **take-one-or-two**: a heap of n counters, and a move takes one or two. Heap 0 has no move and
  is lost. Working back, 1 and 2 are won, 3 is lost (both its moves reach won heaps, and its
  counter falls 2, 1, 0), and the pattern repeats: 0, 3, 6 and 9 are lost. The caption confirms
  there are no draws.
- **cycle-resolved**: A, B and C form a cycle of moves, but C can also move to the end position
  T. So C is won (move to T), B, whose only move is to C, is lost, and then A and F, which can
  move to B, are won. D can move only to A or C, both won, so D is lost and E wins by moving to
  D. A cycle alone does not make draws.
- **draws**: A and B can move to each other, and their only other move is to W, which is won.
  Neither can be forced out of the A–B loop, so both are draws, and so are D and E, which can
  reach the loop and have nothing better. Meanwhile the labels around them still resolve: T is
  lost, W won, L lost, C won (move to L), F lost and G won. The caption counts the four draws.

## Cost

Building the lists of predecessors takes O(V + E) for V positions and E moves. Each position is
dequeued at most once, and when it is, each of its incoming moves is looked at once, so the whole
analysis is O(V + E) time and O(V + E) space. In practice the cost is dominated by V: the method
needs every position in memory, or at least an index of them.

## Pitfalls

- **Count moves, not positions.** If two different moves lead from u to the same position, the
  counter must count both, or u can be labelled lost too early.
- **A won predecessor stays won.** Once a position is labelled, later updates must skip it; the
  topic checks that before inspecting a move.
- **Draws are not a separate pass.** Do not try to detect cycles directly: a cycle can be won or
  lost, as **cycle-resolved** shows. Draws are simply what the propagation never reaches.
- **The player to move matters.** Labels are relative to the player whose turn it is. For games
  where the two sides move differently (chess), each position includes whose turn it is, and a
  win for one side is a loss for the other.

## In practice

Retrograde analysis builds **endgame tablebases**. For chess, every position with up to seven
pieces has been solved this way (the Lomonosov and Syzygy tablebases), giving the result and the
distance to mate or to a capture for each one; engines look them up instead of searching.
Checkers was solved in 2007 by combining huge retrograde databases of endgames with forward
search from the start, and games such as awari and nine men's morris were solved entirely or
largely backwards. The same backward induction appears outside games, for instance in verifying
which states of a system can be forced into a safe or unsafe set.
