## The idea

Minimax reads every leaf of the game tree, yet much of that reading cannot change the
answer. Suppose Max has already found a move worth 5. While examining the next move, it
turns out that Min has a reply there worth 2. Min might have an even better reply, but it no
longer matters: this move is worth at most 2 to Max, the move worth 5 stays the choice, and
Min's remaining replies need not be looked at.

**Alpha-beta pruning** is minimax carrying two numbers down the tree. **Alpha** is the score
Max can already be sure of from choices made higher up; **beta** is the score Min can be
sure of. Play that matters lies strictly between them. A Max position raises alpha as its
moves come back, a Min position lowers beta, and as soon as `beta ≤ alpha` the position is
abandoned: one of the players has something at least as good elsewhere and will not let the
game come here.

The picture uses the conventions of the minimax page: a leaf shows its score, and an
undecided node shows a placeholder `0` with `max` or `min` beside it. A node being examined
shows its alpha and beta instead, starting at -∞ and +∞ ("no bound yet"), and its number is
the best reply found so far. At a cutoff the caption gives the two numbers and every node
of the subtrees that are skipped turns grey. A finished node with `≤2` or `≥6` beside it was
only settled as far as it needed to be: it is worth at most 2, or at least 6.

## Why it works

The value returned for a position is its true minimax value whenever that value lies
strictly between the alpha and beta it was called with. Otherwise the return is only a
bound on the right side: at most alpha, or at least beta. That is enough, by induction up
the tree. A Max position that receives a bound "at most alpha" from a child would not have
chosen that child anyway, since it already has alpha. One that receives "at least beta"
stops at once, and correctly: Min, higher up, can already hold the game to beta and will
avoid this position whatever its exact value is.

The root is called with the window from -∞ to +∞, which contains every score, so its value
is exact, and so are the values along the line of best play. Follow
**The textbook tree from minimax**. The first move comes back worth 5; on the way a leaf, the
9, is skipped, because the 6 beside it already showed that Min would rather take the 5. In
the second move the first reply is worth at most 2, so "beta 2 ≤ alpha 5" and the other
reply with its two leaves is never visited. In the third, a position is cut after one leaf,
an 8, because Min already holds that move to 7. The answer is 7 by the third move, as
minimax found, from 8 leaves instead of 12.

## Cost

How much is pruned depends on the order in which moves are tried. If the best move comes
first in every position, the bounds are as tight as they can be from the start, and a tree
with `b` moves per position and depth `d` needs about `2·b^(d/2)` leaves instead of `b^d`:
in the same time the search sees twice as far ahead. **Best move first at every position**
reads 7 of 16 leaves, which is exactly `2·2² − 1`. **The same game, worst move first** has
the same positions with every list of moves reversed. No cutoff ever happens, all 16 leaves
are read, and the extra bookkeeping is wasted. With moves in random order the cost falls in
between, around `b^(3d/4)`.

Memory is the same as for minimax: the current path.

## Pitfalls

- **Passing the window down unchanged.** Each child must be called with the alpha and beta
  as they are now, after the earlier children have tightened them. Passing the values the
  position started with is still correct but prunes far less.
- **Treating a bound as a value.** A position that was cut off returns a bound, not its
  value. That is harmless inside the search, but storing it in a table of positions as if
  it were exact gives wrong answers later. Such tables record which kind of number they hold.
- **`<` or `≤`.** Cutting when beta equals alpha is safe if only the value and one best move
  are wanted. A program that wants every best move must wait for `beta < alpha`.
- **Mixing up the roles.** Alpha only ever rises and is changed only at Max positions; beta
  only falls, at Min positions. Negamax folds both cases into one by swapping and negating
  the pair at each level, which is short to write and easy to get wrong.

## In practice

Every classical chess, draughts and Othello engine is alpha-beta at heart, and most of the
engineering goes into ordering moves so that the best one is tried first: captures before
quiet moves, the best move from a shallower search of the same position, moves that caused
cutoffs nearby. Engines search to depth 1, then 2, then 3 and so on, because each pass
supplies the ordering that makes the next one cheap. The pruning is exact: unlike rules of
thumb that drop moves that merely look bad, alpha-beta never changes the value minimax
would return.
