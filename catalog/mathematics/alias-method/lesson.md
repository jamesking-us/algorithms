## The idea

To draw one of n outcomes with given probabilities, the obvious way lays the probabilities end to end
along a line, picks a random point on it, and walks along the running sum until the point is passed.
That takes up to n comparisons per draw (log n with a binary search on the running sums). The **alias
method** (Walker, 1974; this is Vose's 1991 construction) does some work once, up front, so that every
later draw takes one uniform random column and one biased coin flip, whatever n is.

The trick is to rearrange the probabilities into n **columns** of equal height, each holding at most two
outcomes. On the `columns` plane every outcome starts as a bar of height n times its probability, so the
average bar is exactly 1, the line `full`. Bars below 1 go on the `small` stack, the rest on the
`large` stack. Then, again and again, the construction pops one small and one large outcome. The small
outcome keeps its own bar in its column (its **own share**), and the large outcome fills the rest of that
column up to 1 (its **alias share**, a box named like "6 in column 5"; the legend tells the two apart). The large outcome's
bar shrinks by what it gave away; if it drops below 1 it moves to the small stack. When one stack runs
out, whatever is left is exactly 1 and becomes a full column of its own.

To sample: pick a column uniformly, then keep its own outcome with probability equal to its own height,
or else take its alias. The first few samples are shown one by one: the point that lights up is the
part of the column the draw landed in, and the `samples` array counts them. Then the rest are drawn at
once, and the `check` table compares the counts with what the probabilities predict.

What is real and what is a stand-in: the construction and the sampling are the real algorithm. To keep
every language exact, the shares are whole numbers: a weight w out of a total W becomes w × n, and a full
column is W, so there is no floating-point rounding anywhere. Real implementations use floating-point
probabilities and have to mop up the rounding (see Pitfalls). The random numbers come from the shared
generator used throughout this site.

## Why it works

Every step fills exactly one column and removes exactly one outcome from further consideration, and it
keeps one invariant: the bars still to be placed add up to the number of columns still to be filled.
Popping a small bar (below 1) and a large bar (at least 1) always works: the large one has enough to top
up the small one, and what it has left is still at least 0. So after n steps every column is full and
every outcome's probability has been split between its own column and the columns it was an alias in.

Sampling then has the right distribution. Outcome i is drawn with probability (1/n) × (its own height)
plus (1/n) × (the alias share it holds in each other column), which adds up to (1/n) × (n times its
probability), exactly its probability.

In **A loaded die: five small columns topped up from the six** the six has weight 5 of 10, a bar of
height 3; each of the faces 1 to 5 has height 0.6, and the six tops up all five of them with 0.4 each,
which leaves it exactly 1. In **Eight next words with uneven probabilities** "a" first tops up "sun" and
in doing so falls below 1 itself, so it moves to the small stack and is topped up in turn by "the". In
**Equal probabilities: every column is already full** nothing needs moving: every bar is already 1, and
every draw keeps its own outcome.

The final notes compare the cost per draw. The running-sum walk took 4.48 comparisons on average for the
loaded die (the six, which comes up half the time, is last in the list), 3.2 for the words (sorted with
the likeliest first) and 2.54 for four equal outcomes, while the alias table took one column and one coin
each time.

## Cost

Building the table takes O(n): each step does constant work and fixes one column. Each draw is O(1): two
random numbers and one comparison. The table needs O(n) space, two numbers per column. By comparison,
the running-sum walk costs O(n) per draw and a binary search over cumulative sums O(log n), both with no
setup beyond the sums. The alias method wins when many draws are taken from one fixed distribution.

## Pitfalls

- **Floating-point leftovers.** With real-number probabilities, rounding means the last bars are not
  exactly 1 and one stack can empty while the other still holds bars at 0.99999 or 1.00001. They must be
  set to 1 (as the final loop here does); testing for exactly 1 loses outcomes.
- **Changing weights.** The table is built for one distribution. If weights change often, rebuilding
  costs O(n) each time, and a tree of partial sums (O(log n) per draw and per update) is the better tool.
- **The check table is a sample.** The drawn counts scatter around the targets because the draws are
  random; with 6000 samples the counts for the loaded die's small faces range from 581 to 651 around
  600, which is the ordinary spread, not an error in the table.
- **One random number or two.** Some versions split a single uniform number into column and coin.
  That saves a call but needs care so that the coin does not reuse the high bits of the column.

## In practice

The alias method is used wherever one distribution is sampled many times: random walks on weighted
graphs (node2vec and similar graph embeddings), negative sampling when training word embeddings,
particle filters, Monte Carlo simulation and procedural generation. Sampling the next token of a
language model is the same problem, but the distribution changes at every step, so there a single pass
over cumulative sums is used instead; see **Temperature, top-k and top-p sampling**. For other ways of
turning uniform random numbers into a choice see **Fisher-Yates shuffle** and **Reservoir sampling**.
