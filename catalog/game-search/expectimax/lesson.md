## The idea

Minimax assumes that every move not made by Max is made by an opponent who wants Max to lose.
In many games some of those moves are made by dice or by a shuffled deck, which do not care.
Expectimax gives such a position a third kind of node, the chance node, and values it at the
average of its outcomes, weighted by how likely each one is. Max nodes still take the
largest value below them and Min nodes the smallest.

On screen the tree is drawn with its root at the top. Each node is labelled with whose move
it is, `max`, `min` or `chance`, and each leaf with the final score. The edges below a chance
node carry their probability; here every outcome is equally likely, so a node with three
outcomes has `1/3` on each edge. The search walks the tree depth first: the highlighted node
is the one being evaluated, and when its value is known the number appears beside it. The
table `root moves` has one row per move at the root. Its `expectimax` column fills in as the
search returns from each move. Once the search is done, the `minimax` column is filled in
with the value of the same move when every roll is treated as an enemy's choice, that is, the
score the move guarantees whatever the dice do. The move expectimax chooses is marked in the
tree and in the table, and so is the move minimax would choose.

## Why it works

Take **A safe move, a gamble and a mixed bag**. Move 1 leads to a roll whose outcomes both
score 4, move 2 to a coin flip between 0 and 10, and move 3 to a three-way roll between 2, 7
and 9. The chance nodes are worth 4, 5 and 6, so expectimax plays move 3. Minimax sees only
the worst outcomes, 4, 0 and 2, and plays move 1. Both answers are correct for their own
question. If the game is played many times, the move with the highest average wins the most
points in total, which is what the expectimax value measures. If only the worst case
matters, the guaranteed score is the right measure, and minimax gives it.

The reason averages are the right thing to back up is linearity of expectation. Below a
chance node, Max will play well whatever the dice show, so each outcome is worth its own
expectimax value; the node is worth the probability-weighted sum of those values. **Roll
first, then choose** shows this: each chance node there sits above Max nodes, and the
average is taken over Max's best reply to each roll, not over all the leaves. Move 3 offers
a choice between 1 and 2 after one roll and between 12 and 0 after the other; Max would
take 2 and 12, so the roll is worth 7, the best of the three moves, although minimax rates
it lowest.

**Dice, then an opponent** has all three kinds of node: Max moves, a die is rolled, then
Min replies. Move 1 is worth 8 or 1 depending on the roll, an average of 4.5; move 2 is worth
4 either way. Expectimax takes the gamble and minimax the sure 4. In **When the best average
is also the safest** the two agree, and the table shows move 2 best in both columns.

## Cost

Every node is visited once, so a tree with branching factor `b` and depth `d` costs
`O(b^d)` time and `O(d)` memory for the recursion. The trouble is that this is also the best
case. Alpha-beta pruning skips a branch once it cannot change a max or min; an average can
be changed by any outcome, however unlikely, so a chance node normally has to look at all
of them. Pruning below chance nodes is possible only when the scores are known to lie in a
fixed range (the Star1 and Star2 algorithms); then the outcomes not yet seen can move the
average by a bounded amount. Chance nodes also multiply the branching factor: in
backgammon a roll has 21 distinct outcomes, so a search of a given number of moves is far
more expensive than in a game without dice.

## Pitfalls

- **The scale of the scores matters.** Minimax only compares scores, so any change of scale
  that keeps their order leaves its choice unchanged. Expectimax adds them up. In **A safe
  move, a gamble and a mixed bag**, squaring every leaf makes the coin flip worth
  (0 + 100) / 2 = 50 and the three-way roll (4 + 49 + 81) / 3 ≈ 44.7, so the choice moves
  from move 3 to move 2. The leaves must be in the units whose average you actually want to
  maximise, such as points or the probability of winning.
- **The probabilities must be right.** This implementation treats every outcome as equally
  likely. A pair of dice does not: a total of 7 is six times as likely as 2. Using a uniform
  average for a skewed chance event gives wrong values without any sign of error.
- **An opponent is not dice.** Modelling a real opponent as a chance node assumes they move
  at random. That is optimistic against a strong player; minimax's assumption is pessimistic.
  The two results bracket what can be expected.
- **Ties.** A max node keeps the first move with the largest value. Equal averages can hide
  very different risks, as the `minimax` column shows.

## In practice

Expectimax, also called expectiminimax when Min nodes are present, is the standard search
for games with dice or cards: backgammon programs search two or three moves this way with a
learned evaluation at the leaves, and solvers for 2048 treat the tile that appears after each
move as a chance node. It is also the decision-tree calculation used outside games, wherever
a choice is followed by an uncertain outcome and the aim is the best expected result. When
outcomes are too many to enumerate, Monte Carlo tree search estimates the averages by
sampling instead.
