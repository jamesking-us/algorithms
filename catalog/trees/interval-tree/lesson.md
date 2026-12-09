## The idea

A calendar holds meetings, each an interval of time, and the question is: does anything
clash with a new meeting from 22 to 23? Sorting the meetings by when they start does not
answer it. A meeting that started long ago may still be running, so everything that starts
before 23 would have to be checked.

An interval tree answers it in one walk down a tree. It is a binary search tree with one
extra number in every node:

- The tree is ordered by where an interval **starts**. Everything in a node's left subtree
  starts no later than the node, everything in its right subtree no earlier.
- Every node also stores **max**: the largest end point among all the intervals in its
  subtree, its own included.

On screen a node is a box with two cells, the start and the end of its interval, and its
max is the badge beside it. Intervals are closed: `[15, 21]` and `[21, 30]` overlap,
because both contain 21. Two intervals overlap exactly when each starts no later than the
other ends.

The max is what makes pruning possible. If a subtree's max is less than the start of the
query, every interval in that subtree has ended before the query begins, and the subtree
can be skipped without reading any of it.

**Find one overlap: whole subtrees are ruled out by their max** asks first for `[34, 36]`.
The root `[15, 21]` does not overlap it. Its left subtree has max 28: three intervals,
none of which reaches 34, so the walk goes right and the top of that subtree is greyed
out. The same happens one level down, and the third node read, `[33, 40]`, is the answer.
Seven intervals are stored and three were read.

The tree here is **not rebalanced**. The inputs insert the middle interval first so that
it stays shallow. A real interval tree adds max to a self-balancing tree; see In practice.

## Why it works

The search for one overlap is this loop, starting at the root:

1. If the interval in this node overlaps the query, stop.
2. Otherwise, if there is a left subtree and its max is at least the start of the query,
   go left.
3. Otherwise go right.

Going right in step 3 is safe for the reason above: nothing on the left reaches the query.

Going left in step 2 is the subtle half, because it gives up the right subtree without
looking at it. Suppose the walk goes left and there is no overlap there. Some interval on
the left ends at max, which is at or after the start of the query. It does not overlap the
query, so it must lie entirely after it: it starts after the query ends. Everything in the
right subtree starts later still, because the tree is ordered by start. So nothing on the
right overlaps either. Going left can never miss an answer that going right would have
found.

The second query of the same input, `[22, 23]`, shows this. At the root the left subtree
has max 28, which reaches the query, so the walk goes left and the right subtree is ruled
out, although its intervals lie on both sides of the query. The answer `[9, 28]` is found
on the left: it starts long before the query and is still running, which is the case a
plain sorted list handles badly.

**A miss: the query falls in a gap and the walk runs off the tree** asks for `[29, 31]`.
The walk follows the same rule, reads three nodes, and leaves the tree below `[33, 40]`.
By the argument above, that is proof that nothing overlaps.

To find **every** overlap, one path is not enough, but the same two facts still prune.
**Find every overlap: both ends of the tree are pruned** walks the tree in order for
`[19, 22]`. A subtree whose max is below 19 is skipped whole; here that is `[2, 6]`. And
once a node starts after 22, so does everything to its right: `[24, 27]` is read, and its
right subtree is skipped. The three overlapping intervals are marked as they are found,
and `overlaps` counts them.

Inserting must keep max true. A new interval becomes a leaf, as in any binary search tree,
and the only nodes whose subtree changed are the ones on the path down to it. **Insert:
the new end point raises max on the way back up** adds `[26, 45]` at the bottom, and the
badges on the three nodes above it change to 45 one after another, up to the root. The
climb stops at the first node whose max is already as large: every node above that one has
a max at least as large too. That is why `[41, 43]` and `[7, 10]` change no badge at all,
and `[12, 29]` changes two and stops below the root.

## Cost

| Operation | Nodes read, in a tree of height h |
|---|---|
| Insert | O(h) down, and at most h badges updated |
| Find one overlap | O(h): one path, whatever the answer |
| Find all k overlaps | O(min(n, (k + 1) · h)) |

Space is O(n): one extra number in each node. In a balanced tree h is O(log n), and those
are the figures given for this topic. The tree on screen is not balanced, so intervals
inserted in increasing order of start would make h equal to n.

Finding one overlap can stop at the root, and never reads more than one node on each
level.

## Pitfalls

- **Forgetting max when the tree changes shape.** Every operation that changes a subtree
  must repair max above it. A rotation changes the subtrees of the two nodes it turns, so
  both must be recomputed, lower one first, from the node's own end and its children's
  max. Deletion must recompute the whole path, because max can go down as well as up.
- **Testing the wrong subtree.** The rule looks at the max of the **left** child, not of
  the node itself, and goes right when there is no left child.
- **Closed or half-open.** With closed intervals the tests are `start <= high` and
  `low <= end`. With half-open intervals such as `[9:00, 10:00)` both become strict, and
  the pruning test changes with them. Mixing the two reports meetings that only touch as
  clashes, or misses them.
- **Expecting a particular answer.** Find-one returns some overlapping interval, not the
  first or the longest.
- **Equal starts.** Several intervals may start at the same point. The order needs a tie
  break, here the end point, or equal intervals must be allowed on one side.
- **Find-all is not always fast.** If the query overlaps most of the intervals, the walk
  reads most of the tree, as it must.

## In practice

The textbook version is a red-black tree with max added to each node, repaired in every
rotation; a field that can be computed from a node and its two children can always be
maintained this way. The Linux kernel has a generic one, used among other things to find
the memory mappings that cover a range of a file. Databases and genome tools use the same
idea to find the rows or the genes that overlap a range, and schedulers and calendars use
it for clashes.

There are other structures with the same name. The **centred interval tree** stores at
each node all the intervals that contain a chosen centre point; it is built once and is
good at "which intervals contain this point". A **segment tree** cuts the line at every
end point and is better when the question is about a quantity summed over a range. When
the intervals never change, sorting them and keeping a running maximum of the end points
does the job of this tree with two arrays.
