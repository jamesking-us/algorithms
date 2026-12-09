## The idea

Minimax is usually written twice: one branch for Max, who takes the largest value, and one
for Min, who takes the smallest. In a zero-sum game one player's gain is exactly the other's
loss, so both branches can be folded into one. Let the value of a position be its value *for
the player to move*. Then a move is worth to the mover the negative of what the resulting
position is worth to the opponent, and every position simply takes the maximum:

`value(p) = max over moves m of −value(p after m)`

That is negamax. Alpha-beta pruning carries over unchanged, except that the window is
negated and swapped on the way down: the child is searched with `(−beta, −alpha)`.

The second idea is iterative deepening. Rather than search once to the full depth, search to
depth 1, then 2, then 3, each pass starting from scratch. The shallow passes are cheap, and
each one leaves behind which move was best in every position it searched. The next pass
tries that move first, and alpha-beta prunes most when the best move comes first.

On screen each node is labelled `Max` or `Min` for the player to move and shows its value
for that player once searched. Before that, the nodes at the bottom show their scores as
given, from Max's point of view; at a `Min` node the search flips the sign. The call stack shows `depth`, `alpha` and `beta` for each
call. Positions where the look-ahead stops and the score is only an estimate are marked as
the frontier; positions where the game really ends are marked as visited; pruned subtrees
are marked as rejected. The table `passes` records, for each depth limit, the root's value,
the move chosen and how many positions the pass looked at. At the end the line of best play
is marked.

## Why it works

Negamax computes exactly what minimax computes. At a Max node the value for the mover is
the minimax value; at a Min node it is the negative of it, and the maximum of negated values
is the negated minimum. One function, one comparison and one sign flip replace two mirrored
branches, which is why chess programs are almost always written this way.

**A move that looks best one move ahead** shows why the depth matters. With depth limit 1
the root sees the estimates 8, 3 and 2 and picks move 1. At depth 2 Min's best replies give
6, 4 and 1: move 1 still wins. At depth 3 the line through move 1 ends in 2 while move 2
holds 6, so the answer changes to move 2. Each pass is a complete answer for its depth; a
program with a time limit plays the move of the last pass that finished.

**The best move listed last** shows the reordering pay off. The best move at the root is
move 3, and in input order the search would meet it last, after two moves that are only
refuted by looking at many of their replies. The depth 1 pass already finds move 3 best, so
every later pass tries it first, and the narrow window it produces prunes the other moves
quickly. The depth 3 pass looks at 16 positions; with the moves in input order it would have
looked at 22.

## Cost

With good move ordering, alpha-beta on a tree of branching factor `b` and depth `d` looks at
about `b^(d/2)` positions; with bad ordering it degrades to the `b^d` of plain minimax.
Iterative deepening repeats the shallower passes, but each pass costs roughly `b` times the
one before, so all the earlier passes together cost about `1/(b − 1)` of the last one. For a
chess position with some 35 moves that is under 3%, and better ordering more than pays for
it. In these tiny trees the repetition is relatively expensive: in **A move that looks best
one move ahead** the three passes look at 4, 8 and 18 positions, 30 in all, against 17 for a
single depth 3 search in input order. Memory is `O(d)` for the recursion plus whatever is
kept to remember the best moves.

## Pitfalls

- **Ordering by a shallow search can mislead.** In **A move that looks best one move ahead**
  the depth 2 pass ranks move 1 first, so the depth 3 pass searches it first, and it turns
  out to be bad there. That pass looks at 18 positions, one more than input order would
  have needed. The shallow pass is a heuristic, usually right but not always.
- **Whose point of view.** The score at a leaf must be given for the player to move there.
  Forgetting the sign flip at Min's leaves makes Min play for Max, and the program still
  returns plausible-looking numbers.
- **Negating infinity.** The window starts at `(−∞, +∞)`. With integers, using the smallest
  representable value as `−∞` is a bug: its negation overflows. Use a symmetric bound such as
  ±1,000,000, as here.
- **Games that end early.** In **An uneven tree four moves deep** some lines end before the
  depth limit. Their scores are exact, not estimates, and must be used as they are; the
  search must not try to expand a position that has no moves.
- **The horizon effect.** However deep the last pass goes, something important can happen
  one move beyond it. Real programs extend the search past captures and checks.

## In practice

Negamax with alpha-beta and iterative deepening is the skeleton of nearly every classical
chess, checkers and Go-before-neural-networks engine. The move found best at each position
is stored in a transposition table, a hash table keyed by position, which also catches the
same position reached by different move orders. Further ordering tricks (killer moves, the
history heuristic) and narrower windows (aspiration windows, principal variation search)
build on the same loop. Iterative deepening is also what makes these programs usable under a
clock: a move is ready after the first pass, and each pass that finishes in time improves it.
