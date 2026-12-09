## The idea

A balanced search tree is the right shape when every key is equally likely to be looked up.
When some keys are wanted far more often than others, a lopsided tree can be better: put the
popular keys near the root and let the rare ones sink.

Finding a key at depth `d`, counting the root as depth 1, takes `d` comparisons. If each key
has a known frequency, the cost of a tree is the sum of frequency × depth over its keys: the
comparisons made by all the lookups together. The task is to find the search tree with the
lowest cost. In **Three keys** the balanced tree with 20 at the root costs 176 and the best
tree costs 142.

The keys are sorted, so any subtree holds a contiguous range of them. That makes ranges the
natural subproblems. In the `cost` table, the cell in the row of key `i` and the column of
key `j` holds the cost of the best tree built from the keys `i` to `j` alone. The `root`
table holds the key at the root of that tree. Only cells on and above the diagonal are used.

A cell on the diagonal is a single key: a tree of one node, costing its frequency. The rest
is filled **by range length**, shown in `range length`. To fill a cell, try each key of its
range as the root. The keys to its left form one shorter range and the keys to its right
another, and both costs are already in the table: one cell flashes to the left in the same
row and one below in the same column. Keep the root with the smallest sum, then add the
frequencies of every key in the range.

The top-right cell is the answer, shown in `comparisons`. The tree is then built from the
`root` table: the top-right cell names the root, which splits the keys into two ranges, each
with a cell of its own. The cells used turn orange as the nodes appear. The small `×25`
beside a node is its frequency.

## Why it works

`cost[i][j] = min over r of (cost[i][r − 1] + cost[r + 1][j]) + f[i] + … + f[j]`,

where an empty range costs nothing.

Whatever the best tree for a range is, some key `r` is its root. The keys smaller than `r`
must form its left subtree and the larger ones its right subtree, since it is a search tree.
The two subtrees do not affect each other, so each should be the best tree for its own
range. Hanging them under `r` moves every one of their keys one level down, which costs each
key its frequency once more, and the root itself costs its frequency once. Together that is
the sum of all the frequencies in the range, whichever root is chosen.

Both subranges are strictly shorter than the range, which is why filling by length works.

## Cost

There are about n²/2 cells, and a cell for a range of `L` keys tries `L` roots: **O(n³)**
time and **O(n²)** space. Seven keys take 77 trials, where there are 429 different search
trees to choose from. Twenty keys take 1,520 trials for more than 6.5 billion trees.

Knuth showed that the best root of a range never lies outside the best roots of the two
ranges one key shorter, `root[i][j − 1]` and `root[i + 1][j]`. Trying only the roots between
them brings the time down to O(n²).

## Pitfalls

- **Greedy fails.** Putting the most wanted key at the root looks sensible. In **Five keys**
  that is key 50, and the best tree with 50 at the root costs 225. The best tree overall has
  20 at the root and costs 210: it keeps both 10 and 50 at depth 2.
- **Balanced is not always best.** In **Halving frequencies** each key is wanted more than
  all the larger keys together, and the best tree is a chain: 120 comparisons against 139
  for the balanced tree. In **Seven keys** all frequencies are equal and the best tree is
  the perfectly balanced one.
- **Ties.** With equal frequencies many roots tie. This version keeps the smallest key among
  equals. In **Five keys** the roots 20 and 40 both give 210.
- **Failed lookups.** This version counts only searches for keys that are present. The full
  textbook version also has a frequency for each gap between keys, where a search for a
  missing key ends. The recurrence has the same shape.
- **The frequencies must be known and stable.** The tree is built once and never changes. If
  the pattern of lookups drifts, it is the best tree for the wrong data.

## In practice

Optimal search trees suit static tables that are built once and searched many times, such
as the keywords of a programming language or the words of a spelling dictionary. Today a
hash table usually does that job, so the algorithm matters more for its technique than for
its use.

When the frequencies are not known in advance, a splay tree moves each key it finds to the
root and comes within a constant factor of the optimal static tree without being told
anything.

The recurrence is the same range-splitting pattern as matrix-chain multiplication. Huffman
coding solves the related problem in which the keys sit only at the leaves and their order
is free, and there a greedy method is enough.
