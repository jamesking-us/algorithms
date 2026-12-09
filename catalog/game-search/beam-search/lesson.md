## The idea

Breadth-first search explores a graph level by level: first every state one step from the
start, then every state two steps away, and so on. It finds the shortest path, but the
number of states per level can grow without limit. Beam search keeps the level structure
and throws most of each level away. Every state at a level is scored by a heuristic guess
of its distance to the goal, and only the best `width` of them, the beam, go on to produce
the next level. The rest are dropped for good.

On screen, the number beside each state is its guess; the goal's guess is 0. The queue
`beam` holds the states kept at the current level. Each of them in turn is expanded: its
neighbours that have not been seen before are pushed into the priority queue `candidates`,
ordered by guess, and marked as the frontier. When the level is complete the candidates are
popped in order. The first `width` of them enter the beam and the edge that reached them is
drawn as part of the search tree; the others are marked as rejected. The variable `level`
counts the levels. If the goal enters the beam, the path back to the start is marked.

## Why it works

Within a level the states are ranked by the guess, so the beam holds the states that look
closest to the goal. If the guess is good, the goal is among them at every level and is
found after looking at no more than `width` states per level. Width 1 is greedy best-first
search without backtracking: always step to the most promising neighbour. Width infinity is
breadth-first search. The width is a dial between the two.

**Width 1 is greedy search** shows the cheap end failing. From S the guesses are 3 for A
and 5 for B, so A is kept and B dropped. From A the only new state is C, guess 2, and from
C only D, guess 1: the guess keeps falling, but D is a dead end. After four levels the beam
is empty. **Width 2 on the same map** keeps B as well. At level 2 the candidates are C (2),
E (4) and F (6); C and E are kept. At level 3, C's neighbour D has guess 1 and E's
neighbour is the goal G, guess 0, which enters the beam: S, B, E, G, three steps.

## Cost

Each level expands at most `width` states. With `b` neighbours per state, a level produces
at most `width × b` candidates, which are sorted or kept in a heap, so a search of depth `d`
costs `O(d × width × b × log(width × b))` time. Memory is the beam and the candidates,
`O(width × b)`, plus the record of states already seen. Compare breadth-first search, whose
levels can hold `b^d` states. That bound is the reason beam search exists. The price is that
it is neither complete (it can miss a path that exists) nor optimal (the path it finds need
not be the shortest).

## Pitfalls

- **What is dropped is gone.** In **The only route starts with the worst-looking state** the
  start has three neighbours: A and B with guess 2 and C with guess 6. Width 2 keeps A and B.
  Both lead into dead ends, D and E, whose guesses of 1 look even better, and after three
  levels the beam is empty. The only route to the goal went through C, which was dropped at
  the first level. Nothing in the algorithm goes back for it.
- **Widening helps, but only up to the problem's own width.** **Width 3 keeps the
  unpromising state** keeps C and finds the path S, C, F, H, G. On this map no level has more
  than three candidates, so width 3 is the same as breadth-first search here. In general,
  no fixed width is safe.
- **A misleading guess is worse than none.** Both dead ends look closer to the goal than the
  real route, and beam search trusts the guess completely. Breadth-first search, which ignores
  it, would not be fooled.
- **Ties.** Candidates with equal guesses are ranked by state number here. Which of two equal
  candidates survives the cut can decide whether the goal is found.
- **Revisits.** States already seen are not proposed again. Without that rule, a state can
  re-enter the beam from a later level and the beam fills up with copies.

## In practice

Beam search is the standard decoding method for sequence models: in machine translation and
speech recognition each level is one more word, the score is the model's probability of the
sequence so far, and a beam of 4 to 10 partial sentences usually finds a far better output
than picking the single most likely word at each step. It is also used in planning,
scheduling and parsing whenever the levels are too wide to keep. When completeness matters,
variants that back up and widen the beam after a failure, or a best-first search such as A*
with an admissible heuristic, are the alternatives.
