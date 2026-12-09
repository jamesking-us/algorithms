## The idea

Local search moves to the best neighbouring answer until no neighbour is better, and then it
is stuck. **Tabu search** keeps going. It always takes the best neighbouring move, even when
that move makes the answer worse, and it keeps a short memory of recent moves so that it does
not simply walk back to where it came from.

The problem here is **maximum cut**: split the nodes of a weighted graph into two sides so
that the edges running between the sides weigh as much as possible. A move flips one node to
the other side. Three rules make the search:

- **Best move:** flip the node whose move gains the most (or loses the least).
- **Tabu list:** a node that has just moved may not move again for the next *tenure*
  iterations.
- **Aspiration:** a tabu move is allowed anyway if it would produce a better cut than any
  seen so far.

On screen the two sides are blue and purple, and edges in the cut are green. The **moves**
table holds, for every node, the gain from flipping it now and the iteration it is tabu until;
tabu entries are grey. The chart plots the current cut and the best cut seen.

## Why it works

Flipping a node `v` changes only the edges at `v`: those to the same side join the cut and
those to the other side leave it. So the gain is

`gain(v) = (weight to v's own side) − (weight to the other side)`

and after a flip only the gains of `v` and its neighbours change. The search reads the gains
from the table and updates them edge by edge, which is what the highlighted edges show after
each move.

All three inputs use the same six-node graph and start from the same split, {A, B} against
the rest, with a cut of 34. That split is a **local optimum**: every gain in the table is
negative, so plain local search would stop here. The best cut is 37.

**Tenure 2: climb out of a local optimum** takes the least bad move twice, C and then F, and
the cut falls to 27. Because C and F are tabu, the search cannot undo them; it has to look
elsewhere. Moving B, then C again once its tenure has run out, then D and F climbs back
through 31 and 34 to 35, and to 37 at iteration 6. Later moves
wander again, and at the end the search returns to the best cut it saw.

**Tenure 0: no memory, so it cycles** has no tabu list. From 34 the least bad move is C, which
gives 31. From 31 the best move is C again, straight back to 34. The chart is a saw-tooth
between 34 and 31 for all twelve iterations, and the search never sees anything better.

**Tenure 4: a tabu move allowed by aspiration** keeps moves tabu for longer. Twice the best
move is one that is still tabu, C and later F, but it would beat the best cut so far, and the
note says aspiration allows it. Without that rule the search would have to take a worse move
instead.

## Cost

| Measure | Cost |
|---|---|
| Choosing a move | O(n): read every node's gain |
| Updating after a move | O(deg v): one gain per neighbour |
| Memory | O(n): the sides, the gains and the tabu table |

The number of iterations is chosen in advance. Tabu search gives no guarantee of finding the
optimum; it is a heuristic, like simulated annealing.

## Pitfalls

- **Tenure too short.** As in the tenure 0 input, the search falls back into the cycle it was
  trying to leave. Cycles longer than the tenure are still possible.
- **Tenure too long.** Most moves become tabu and the search is forced into poor ones. With
  every node tabu, no move is allowed at all.
- **Forgetting the best answer.** The search spends most of its time on worse answers than its
  best; keep the best and return it.
- **Recomputing gains from scratch.** That costs O(edges) per move instead of O(degree).
- **Ties.** The order in which equal gains are compared decides the path. Here the first node
  in label order wins, so runs are repeatable.

## In practice

Tabu search was introduced by Fred Glover in 1986 and is used for scheduling, vehicle routing,
timetabling and graph problems like this one. Real implementations usually make *attributes*
of moves tabu rather than whole answers, add a long-term memory that pushes the search towards
parts of the space it has not visited (diversification) or back to good regions
(intensification), and vary the tenure at random within a range.
