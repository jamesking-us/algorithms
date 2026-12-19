## The idea

Minimax needs one of two things: a tree small enough to search to the end, or a function
that says how good an unfinished position is. Many games offer neither. Monte Carlo tree
search gets by with the rules alone. To judge a position it plays the game out from there
with random moves and sees who wins. One random game says little, but the search plays many
of them, and it does not spread them evenly: it grows a tree of the moves tried so far and
sends most games through the moves that have done well.

Each iteration has four steps.

1. **Select.** Start at the root and walk down the tree. At each position pick the move with
   the best score, until a position is reached that has a move not tried yet.
2. **Expand.** Add the position after one untried move as a new node.
3. **Play out.** Finish the game from the new node with random moves.
4. **Back up.** Add the result to every node on the way back to the root.

The game here is a small Nim: one pile of stones, a move takes 1, 2 or 3 of them, and
whoever takes the last stone wins. A moves first. On screen a node shows how many stones
are left, and the links below it are the moves, taking 1, 2 or 3 from left to right. The
note above a node, to its right, reads `wins/games`: how many games have passed through the node, and how
many of them were won by the player who made the move into it. So the player choosing a
move looks for a child with a high ratio. The root's note counts for B, as if B had just
moved.

The score used in step 1 is called UCB1:

`wins/games + c × sqrt( ln(games of the parent) / games )`

The first term prefers moves that have won. The second is a bonus for moves that have been
tried rarely compared with their parent; `c` sets how much it weighs. The first six
iterations are shown in full, with the score of each move among the variables and the
random game described in a note. After that only the new node and the changed counts are
shown.

## Why it works

Follow **Five stones**. The first three iterations add the three moves from the root, one
each, and one random game decides how each of them looks: taking 1 and taking 2 happen to
win, taking 3 loses. In iteration 4 every move has one game, so the bonus is the same for
all, 1.4 × sqrt(ln 3) = 1.467, and the scores are 2.467, 2.467 and 1.467. The first of the
best is followed, a node is added below it, and the result of the random game is counted in
all three nodes on the path. In iteration 5 the move just visited has a smaller bonus, so
the other winner gets its turn.

The bonus shrinks as a move is visited and grows, slowly, while it is passed over. That
gives two guarantees. No move is abandoned for good, so one unlucky game cannot hide a good
move for ever. And a move that keeps losing is visited only as often as the logarithm
allows, so almost all games go through the better moves. The same holds at every level of
the tree, for the player whose turn it is there. As the counts grow, the games passing
through a node are less and less random: the top of each game is chosen by the tree, and
only its tail is left to chance. The ratios therefore drift towards the values minimax
would compute.

The end of the run shows it. Taking 1 leaves four stones, a lost position for B, and that
node reads 29/35. Below it, all three of B's replies have poor ratios for B (4/15, 2/11 and
0/8), because under each of them the tree has found the move with which A takes the rest.
The search answers with the most visited move from the root: 35 of the 50 games began with
taking 1.

## Cost

An iteration walks down the tree, plays one random game and walks back up, so it costs
about the length of a game; `n` iterations on a game of depth `d` take time proportional to
`n × d`. Each iteration adds at most one node, so the memory is proportional to `n`. There
is no fixed amount of work after which the answer is right. The search can be stopped at
any time and gives the best answer it has, and **Ten iterations** shows what that can mean.
Taking 3 won its first random game only because B answered badly. The tree then finds B's
good reply, taking the last two stones, and the ratio falls from 2/2 to 2/5. But the run
ends while that move is still the most visited, and the answer is wrong.

## Pitfalls

- **No bonus, no second chance.** In **No exploration bonus** `c` is 0. Taking 1, the
  winning move, loses its first random game and stands at 0/1 for the rest of the run.
  Taking 2 has won a few games, and any ratio above zero beats 0/1, so 48 of the 50 games
  go through it, although the node below it where B takes all three stones reads 43/43.
  With too large a `c` the opposite happens: every move gets the same attention, the tree
  grows wide instead of deep, and the result is no better than averaging random games.
- **A lost position looks undecided.** With **Four stones** every move loses against good
  play. The games stay spread over the three moves (23, 16 and 11), and none has a good
  ratio. The search still names the most visited move; the 6/23 beside it is the warning.
- **Whose wins are counted.** A node's wins belong to the player who moved into it, and
  that player changes at every level. Counting every node from A's side makes the search
  choose B's worst replies instead of the best ones.
- **Random games can be a poor judge.** Where sensible play looks nothing like random play,
  the first impressions are wrong and take many iterations to correct. Serious programs
  play their games out with a quick rule of thumb, or replace them by a learned estimate.
- **Reproducing a run.** The scores decide which node is added next, so the last digit of a
  square root can change the whole tree. To make the eight language versions agree, this
  implementation computes the logarithm and the square root itself from + − × ÷, the
  square root by a fixed number of Newton steps.

## In practice

Monte Carlo tree search made computer Go competitive after decades in which alpha-beta had
failed there: a Go position has hundreds of moves and no simple evaluation. AlphaGo and
its successors kept the tree and guided it with neural networks that suggest which moves to
try first and estimate who is winning; in AlphaZero that estimate replaces the random game
altogether. The method is
also used for games with chance or hidden information, for programs that must play a game
given only its rules, and for planning problems such as scheduling, where a "game" is a
sequence of decisions and a "win" is a good schedule. Where a good evaluation function and
a modest number of moves are available, as in chess, alpha-beta search was long the
stronger choice.
