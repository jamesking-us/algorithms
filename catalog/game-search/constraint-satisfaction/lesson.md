## The idea

Colour a map so that no two regions that share a border have the same colour. This is a
**constraint satisfaction problem**: there are variables (the regions), each has a domain of
possible values (the colours), and constraints say which combinations are allowed (the two
sides of a border must differ). Timetables, Sudoku and the configuration of products have
the same shape.

The basic method is backtracking. Pick a region, give it a colour, go on to the next
region, and if a region cannot be coloured, come back and change an earlier choice. What
makes it practical is not waiting for the clash. After each choice, **forward checking**
crosses that colour off the list of every uncoloured neighbour. If some neighbour's list
becomes empty, the choice is undone at once, long before the search would have reached that
neighbour.

On screen the map is a graph: regions are nodes, borders are edges, and the small number
beside a coloured region is its colour (colours are numbered from 1). The table holds the
lists. Each row is a region and each column a colour: a green cell is the colour chosen, a
grey cell is a colour ruled out for now, either by a coloured neighbour or because it was
tried and failed, and a blank cell is still possible. The call stack has one frame for each
region coloured so far, and `backtracks` counts the choices that had to be undone.

## Why it works

Backtracking tries, for each region in turn, every colour still on its list, and gives up on
a partial colouring only when a region has none left. A colour is crossed off a list only
when a neighbour has that colour, and no solution that extends the current choices could
use it. So nothing that could lead to a solution is skipped, and the search ends either with
a complete colouring or with proof that there is none. Undoing a choice must restore exactly
the colours that choice crossed off, which is why each call keeps its own list of them.

**Australia in three colours** goes straight through: seven choices, none undone.
**The same map in an unlucky order** shows what forward checking misses. After the first two
choices SA can only take colour 3, and Q only 1 or 3. Colouring NSW with 1 leaves Q with
only 3 as well. SA and Q share a border and both need colour 3, so the position is lost, but
forward checking only looks from the region just coloured to its neighbours and does not
notice. The search carries on to T and V, fails, and then tries the other colours of T, an
island that has nothing to do with the problem, failing in the same way each time: 13
choices are undone before NSW is changed.

There are two standard remedies, and the next two inputs apply one each to that same order.
**Unlucky order, but most constrained region first** chooses the region with the fewest
colours left (the "minimum remaining values" rule) instead of the next in line. SA, with one
colour left, is taken third, then Q, and nothing is ever undone. **Unlucky order with AC-3**
keeps the order but reasons further after each choice. AC-3 keeps a queue of borders to
re-examine: when a region is down to a single colour, that colour is crossed off its
neighbours' lists too, and any neighbour whose list shrank has its own borders queued again.
After two choices the chain SA, Q, NSW, V leaves every region except the island T with
exactly one colour.

## Cost

With `n` regions and `d` colours there are `d^n` colourings, and in the worst case
backtracking visits a large part of them: deciding whether a map can be coloured with three
colours is NP-complete. **Four countries that all touch** is a small instance of the bad
case. Belgium, Germany, France and Luxembourg each border the other three, three colours
cannot work, and the search undoes 15 choices to prove it. When nothing is undone the work
is one pass over the regions and their borders.

Forward checking costs a look at each neighbour per choice. AC-3 costs more per choice,
since it may revisit a border every time a list shrinks, and it pays for itself when it
prevents a deep dead end. The table of lists takes `n · d` cells.

## Pitfalls

- **Restoring too much or too little.** When a choice is undone, only the colours crossed
  off by that choice come back. Colours crossed off by earlier choices stay off.
- **Believing the lists.** Non-empty lists do not mean a solution exists. Forward checking
  let SA and Q both sit at "only colour 3"; even AC-3 looks at one border at a time and can
  miss conflicts that need three regions to see.
- **Thrashing.** Plain backtracking returns to the most recent choice, even when that choice
  had nothing to do with the failure, like T above. Good ordering avoids most of it; smarter
  solvers jump back to a choice that was actually involved.
- **Order of values.** This implementation tries colours in numerical order. Trying first
  the colour that rules out the fewest options for the neighbours finds solutions sooner.

## In practice

Constraint solvers are used for timetabling, rostering, assigning radio frequencies, and
register allocation in compilers, which is graph colouring exactly. They combine the three
ingredients shown here: search, propagation after every choice, and heuristics for what to
try first, with "fewest values left" the usual default. Problems that are purely yes-or-no
are often handed to SAT solvers, which add learning from each dead end. For maps in
particular, four colours always suffice, but finding out whether three do remains hard in
general.
