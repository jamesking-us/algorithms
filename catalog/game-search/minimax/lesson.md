## The idea

Two players take turns, and one number says how the game went: high is good for the first
player, called Max, and low is good for the second, called Min. Draw every way the next few
moves can go as a tree. The root is the position now, each link is a move, and at the bottom
are the outcomes with their scores. Which move should Max make?

Not the one that leads towards the biggest score, because Min moves in between and will not
cooperate. **Minimax** gives every position a value: the score the game will end with from
there if both players choose as well as they can. A leaf's value is its score. A position
where Max is to move is worth the largest of the values below it, because Max will pick
that move. A position where Min is to move is worth the smallest. Work these out from the
bottom up and the root's value is the result of the game; the move that leads to it is the
one to make.

On screen the tree is drawn first. A leaf shows its score. Every other node shows `0` with
`max` or `min` beside it until its value has been decided: the `0` is a placeholder, not a
score. The search goes depth-first, left to right. Nodes on the way down are orange, a node
turns blue when its value is written into it, and the call stack holds one frame for every
node on the current path. At the end the line of play that both sides choose is marked from
the root to a leaf.

## Why it works

The claim is that the value written into a node is the score both players can guarantee
from there: Max can make sure of at least that much, and Min can make sure of no more.

For a leaf there is nothing to show. Take a node where Max moves and suppose the claim holds
for the nodes below it. Max can move to the child with the largest value and be sure of at
least that. Whatever Max does, the game continues from one of the children, and Min can hold
each of them to its value, so Max gets no more than the largest. The same argument with the
roles exchanged covers Min's nodes, and by induction the claim holds all the way up.

In **A textbook tree** the three replies available to Min are worth 5, 2 and 7, so the root
is worth 7 and Max plays the third move. **A tempting 20** is the warning against wishful
thinking. The first move leads towards a leaf worth 20, the best in the whole tree, but Min
answers by going the other way and that move is worth 2. The second move never offers more
than 8 and is worth 6, which is the best Max can be sure of.

## Cost

Minimax reads every leaf. With `b` moves in every position and a look-ahead of `d` moves
there are `b^d` of them: 12 in the first two inputs, 15 in **A deeper, narrower tree**,
where some positions have only one move. In chess `b` is about 35, so looking six moves
ahead already means about 1.8 billion leaves.

Memory is a different story. The search only needs the path it is on, one frame per level,
as the call stack shows. A real program does not build the tree at all, as this page does to
have something to draw: it generates the moves of a position when it gets there.

## Pitfalls

- **Whose turn it is.** Taking the maximum at a level where the opponent moves is the classic
  mistake, and it produces the wishful answer of **A tempting 20**. Many programs avoid the
  two cases by scoring every position from the point of view of the player to move and
  negating the value at each level ("negamax").
- **The value is not a prediction.** It is what Max can guarantee against a perfect
  opponent. Against a weak one another move might win more, but minimax will not gamble.
- **Scores at the bottom are usually guesses.** Few games can be searched to the end, so the
  leaves are positions cut off at a fixed depth and scored by an evaluation function. The
  answer is only as good as that function, and cutting off in the middle of an exchange of
  pieces gives nonsense.
- **Ties.** When two moves have the same value, this implementation keeps the first. That is
  a rule you must choose, and the eight language versions here have to choose the same one.

## In practice

Minimax is the foundation of programs for chess, draughts, Othello and other games in which
two players move in turn, see everything and have opposite interests. Nobody runs it bare:
alpha-beta pruning, the next topic, returns the same value while skipping most of the tree,
and real engines add move ordering, a table of positions already seen, and deeper search
where the position is unsettled. Games with dice put a third kind of node in the tree, one
that averages instead of choosing; games with hidden cards, or with more moves than can be
listed, need other methods, such as the Monte Carlo tree search later in this module.
