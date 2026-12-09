## The idea

Multiplying a `p × q` matrix by a `q × r` matrix in the ordinary way takes `p · q · r`
scalar multiplications. A chain of matrices gives the same product however it is bracketed,
but the amount of work depends heavily on the brackets. In the **Three matrices** input,
`(A B) C` costs 264 multiplications and `A (B C)` costs 840.

The number of ways to bracket a chain grows exponentially, so trying them all is hopeless.
Instead, fill in a table of the best costs of shorter chains.

Each row is labelled with a matrix and its dimensions, and each column with a matrix. The
cell in row `i`, column `j` holds the fewest multiplications needed for the part of the chain
from matrix `i` to matrix `j`. Only the cells on and above the diagonal are used. A cell on
the diagonal is a single matrix and costs nothing.

The table is filled **by chain length**: first every pair of neighbours, then every chain of
three, and so on. The `chain length` variable shows the current length. To fill a cell, try
every place to split its chain into a left part and a right part. Both parts are shorter, so
their costs are already known: two cells flash for each split, one to the left in the same
row and one below in the same column. Add the cost of multiplying the two results together,
and keep the cheapest split.

The top-right cell is the cost of the whole chain.

## Why it works

Let matrix `k` have `d[k]` rows and `d[k+1]` columns. Then `m[i][i] = 0` and

`m[i][j] = min(m[i][k] + m[k+1][j] + d[i] · d[k+1] · d[j+1])` over every split `i ≤ k < j`.

Whatever the order, some multiplication is done last. It joins the product of matrices `i`
to `k` with the product of matrices `k + 1` to `j`, for some `k`. The first is a
`d[i] × d[k+1]` matrix and the second a `d[k+1] × d[j+1]` matrix, so the join costs
`d[i] · d[k+1] · d[j+1]` no matter how the two parts were computed. That means each part
should simply be computed as cheaply as possible. Trying every `k` covers every choice of
last multiplication.

Both parts are strictly shorter than the chain itself, which is why filling by length works.
Filling row by row from the top would not: a cell needs cells below it in its own column.

To recover the order, the code records the best split of every cell. Start at the top-right
cell. Its split names two shorter chains, each with its own cell and its own split. The
cells visited turn orange, one for each multiplication, and the `order` variable shows the
result written with brackets.

## Cost

A chain of `n` matrices has about n²/2 cells, and a cell for a chain of length `L` tries
`L − 1` splits. That is (n³ − n)/6 splits in total: **O(n³)** time and **O(n²)** space.

Six matrices take 35 splits; there are 42 ways to bracket them. Twenty matrices take 1,330
splits; there are more than 1.7 billion ways to bracket them.

## Pitfalls

- **Greedy fails.** In the six-matrix input, always doing the cheapest available
  multiplication next costs 405, and working from left to right costs 324. The best order
  costs 121.
- **The wrong fill order.** Two plain nested loops over rows and columns read cells that
  have not been filled yet.
- **One more dimension than matrices.** `n` matrices are described by `n + 1` numbers, and
  the join cost uses the outer two and the one at the split. This is an easy place for an
  off-by-one error.
- **Ties.** Choose **Square matrices**: every order costs the same. This version keeps the
  leftmost split among equals.

## In practice

NumPy's `linalg.multi_dot` uses this algorithm to choose the order before multiplying a
chain. Database query optimisers choose the order of joins by the same reasoning, with
estimated row counts playing the part of the dimensions.

The pattern of splitting a range at every possible point returns in optimal binary search
trees, in parsing with a context-free grammar, and in triangulating a polygon.
