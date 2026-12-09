## The idea

In 1971 the economist Thomas Schelling moved coins about on a chessboard and asked
how much prejudice it takes to divide a town. Two groups of agents, blue ("Blue group")
and orange ("Orange group"), live on a grid with some empty cells. An agent looks at
the up to eight cells around it and counts its occupied neighbours. It is **content** if
at least a given share of them, "wants alike (%)" in the variables, belong to its own
group; an agent with no neighbours is content too.

Each **round** visits the agents in reading order. An agent that is not content turns
purple ("Not content: moving") for a moment and moves to an empty cell chosen at random.
Rounds go on until everybody is content or the rounds run out. The chart shows, after
every round, the **similar neighbours** line (the share of all neighbours, over all
agents, that belong to the agent's own group) and the **agents moving** line (the share
of agents that moved in that round).

**Wanting 30% alike: still a divided town** starts from a random town where 47% of
neighbours are alike, about what chance gives with equal groups. Only 17.5% of the agents
are unhappy in the first round, and every agent would gladly live with 70% of the other
group, yet after eight rounds everyone is content and 67% of neighbours are alike: blue
and orange patches have formed. **Wanting half alike: sharper borders** starts from the
same town; 40% move in the first round, and the town settles with 83% of neighbours
alike. In **A small minority: it gathers in clusters** there are 56 blue and only 24
orange agents. A random orange agent usually has mostly blue neighbours, so the orange
agents move until they sit in a few clumps of their own. **Wanting 80% alike: nobody
settles** asks for more than a crowded 8 by 8 town can give: almost 90% of the agents
move every round, and the share of alike neighbours only wanders between 42% and 52%.

## Why it works

Moves are not random in effect even though destinations are. An agent leaves a place
where it is outnumbered and stays where it is not, so every move takes one agent away
from a mixed area. That makes the mixed area worse for the agents of the same group
still there, who then leave too: unhappiness spreads along the borders and empties
them, while single-group areas stay put because their members are content. The town
stops changing only when almost every border is a stable line, and stable lines between
large patches are what a divided town looks like. Small individual preferences thus add
up to a collective pattern nobody asked for, Schelling's point about **micromotives and
macrobehaviour**.

The model also needs room. With too few empty cells, or too demanding a threshold, a
content position may not exist for most agents, and they keep moving, as in the last
input.

## Cost

Checking an agent looks at eight cells: `O(1)`. A round checks all `a` agents, and each
move here lists the empty cells, `O(n)` for a grid of `n` cells, so a round costs up to
`O(a · n)`. Keeping the empty cells in an array and swapping a moved agent's old cell
in for its new one brings a move to `O(1)` and a round to `O(a)`. The number of rounds is
small when the threshold is low and unbounded when no arrangement can satisfy everyone.

## Pitfalls

- **Integer percentages.** "At least 30% alike" is checked as
  `same · 100 ≥ similar · occupied`, with no division, so that 1 out of 3 neighbours
  (33%) is exactly the same answer in every language.
- **No neighbours.** An agent surrounded by empty cells has `0 / 0` alike neighbours. The
  rule here calls it content; calling it unhappy makes isolated agents drift for ever.
- **Order of moves.** Agents act in turn, each seeing the moves made before it in the
  same round. Deciding all moves from the old town and then applying them gives
  different (and sometimes clashing) moves.
- **Random destinations.** Schelling's original agents moved to the nearest satisfying
  cell. Random moves are simpler and segregate just as well, but the patches look
  different.

## In practice

The model is a founding example of agent-based modelling in the social sciences, and it
is still the first one taught. It does not explain any real city on its own, but it shows
that strong segregation does not need strong preferences, which shapes how housing
policy and school assignment are discussed. The same "move until content" dynamic is
used to study the sorting of people into online communities, of firms into business
districts, and of particles in mixtures that separate.
