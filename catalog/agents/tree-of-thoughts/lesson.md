## The idea

A model that solves a problem in one pass commits to every step as it writes it. If the third
step was a mistake, everything after it is wasted, and the model has no way back. **Tree of
thoughts** turns the single pass into a search. A partial solution is a **thought**. At every
level a **proposer** suggests a few next steps for each thought being kept, an **evaluator**
gives each suggestion a score, and only the best few go on to the next level. The number kept
is the **width** of the search. A width of one is the ordinary step-by-step chain, called
greedy here because it always follows the best-looking step.

The puzzle on screen is a word ladder: get from `seep` to `slip` by changing one letter at a
time, using only words from a list of twelve. It was chosen because a partial solution can be
checked: every rung is a real word, and the ladder is finished when it reaches the target.

No model is called. The proposer and the evaluator stand in for the two model calls of the
real method. The proposer here is a dictionary lookup: the first three unused words that are
one letter away. The evaluator is a count: 10 points for each letter that already matches the
target, plus, in two of the inputs, a random amount of noise. The search around them (propose,
score, keep the best, prune the rest) is the real mechanism.

Each input runs the puzzle twice. The `greedy chain` tree is the search with width one, and
`tree of thoughts` is the same search with the width of the input. A node shows its word and,
beside it, its score. The legend names the colours: proposed and scored, kept, expanded,
pruned, and the solution path. `model calls` counts one call for each thought expanded and
one for each proposal scored.

## Why it works

The evaluator is a guess about the future, and guesses are sometimes wrong. A chain bets
everything on each guess. A tree hedges: a thought that looks second best is kept alive for
one more level, and if the favourite runs out of moves the search still has somewhere to go.

- **greedy-dead-end**: from `seep` the proposer offers `step` (score 20), `seem` (10) and
  `seed` (10). The chain takes `step`, goes on to `stop` and `shop`, and at level 4 has no
  move left. With three thoughts a level all three first moves survive, and the ladder runs
  through the one that looked worst: `seed`, `sled`, `slid`, `slip`. The chain spent 10 calls
  to fail and the tree 19 to succeed.
- **beam-too-narrow**: two thoughts a level. `seem` and `seed` tie at 10, the tie goes to the
  one proposed first, and `seed` is pruned at level 1. Nothing later can bring it back, so the
  search fails after 12 calls. Width is the only protection against a wrong score, and two was
  not enough.
- **noisy-evaluator**: every score is moved up or down by as much as 15. At level 2 `sled`,
  which is on the only path, is scored 9 and pruned in favour of three words that lead
  nowhere. Three thoughts a level now fail.
- **wider-beam-absorbs-noise**: the same noisy scores with four thoughts a level. `sled`
  survives in fourth place and the ladder is found in 20 calls.

## Cost

With width w, b proposals per thought and depth d, each level makes at most w proposer calls
and w × b evaluator calls, so the whole search makes O(d × w × b) model calls and keeps as
many thoughts. The chain makes O(d × b). In the first input that is 19 calls against 10, and
the gap grows with the width. Each call also carries the partial solution so far as input, so
the cost in tokens grows faster than the call count.

## Pitfalls

- **The scores here are not measurements.** The proposer and evaluator are stand-ins, and the
  noise is a random number added to a letter count. A real evaluator's mistakes are not
  independent from one thought to the next: a model that misjudges one kind of state misjudges
  all of them, and no width fixes a bias shared by every score.
- **A pruned thought is gone.** This level-by-level version never goes back. Variants that
  search depth first with backtracking can, at the price of a less predictable call count.
- **The task must have partial solutions that can be judged.** A word ladder does. An essay
  or a design does not, in any reliable way, and the evaluator then scores style.
- **Check for the goal with a real test when there is one.** Here reaching the target is
  checked exactly, whatever the score says. Trust the evaluator only for the middle.
- **The cost is multiplied, not added.** Most tasks an agent meets do not need a search, and
  paying w × b calls per step for them is waste.

## In practice

The method was introduced for puzzles such as making 24 from four numbers and small
crosswords, where a single pass does poorly and a state can be judged. It is a member of an
old family: it is beam search with a model as the successor function and the scoring function
(see the **Beam search** topic in the game search module), and the same idea with random
playouts in place of an evaluator is Monte Carlo tree search. In agent systems the cheaper
relatives are more common: generate several complete candidates in parallel and pick one with
a real check such as a test suite, or let a reasoning model explore alternatives inside its
own thinking. A search with a model as the judge earns its cost when steps are cheap to
propose, hard to get right in one go, and possible to grade before the end.
