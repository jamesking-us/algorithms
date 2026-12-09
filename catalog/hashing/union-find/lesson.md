## The idea

A disjoint-set structure keeps a fixed collection of elements divided into sets that do not
overlap, and supports two operations: **find**, "which set is this element in?", and
**union**, "merge the sets of these two elements".

Each set is stored as a tree, but with the links pointing the other way from an ordinary
tree: every element has a single link, to its **parent**, and knows nothing about its
children. The element at the top has no parent. It is the **root**, and its number serves
as the name of the whole set. Two elements are in the same set exactly when find gives the
same root for both.

On screen every tree is one set, with its root at the top. At the start each element is
alone. During a find the tag `cur` climbs from the element to its root. A union is a single
new link: one root gets a parent, and its whole tree moves under the other root.

## Why it works

The invariant: **following parent links from any element ends at a root, and two elements
are in the same set exactly when they end at the same root.**

Find follows the links and returns where it ends. Union finds both roots. If they are the
same, the two elements are already together. Otherwise it makes one root the parent of the
other; every element of the first tree now ends at the second root, and no other element is
affected.

That is already correct, but the trees can grow tall. **No optimisations** always puts the
first root under the second, and five unions build a chain of six: finding 0 climbs five
links, and finding it again climbs the same five. Two additions keep the trees short.
Neither changes which elements are together, only the shape of the trees.

- **Union by size** hangs the root of the smaller tree under the root of the larger. An
  element gets one link further from its root only when its tree is the smaller of the two,
  and then it ends up in a tree at least twice as large, which can happen at most log₂ n
  times. **Union by size** repeats the same five unions, and no element ends up more than
  one link from the root.
- **Path compression** adds a second step to find: once the root is known, every element
  that was passed on the way is pointed straight at it. **Path compression** builds the
  chain again; the first find of 0 climbs it and then moves 0, 1, 2 and 3 directly under the
  root, and the second find of 0 is a single step.

**Unions, then finds** uses both together.

## Cost

Let n be the number of elements.

| Version | One find or union |
|---|---|
| No optimisations | O(n) in the worst case |
| Union by size | O(log n) |
| Union by size and path compression | O(α(n)) amortized |

α is the inverse Ackermann function. It grows so slowly that it is at most 4 for any number
of elements that could ever be stored, so in practice each operation takes constant time.
The bound is amortized: it is an average over a sequence of operations, and a single find
can still take O(log n).

The structure needs one link and one size per element.

## Pitfalls

- **Linking elements instead of roots.** Union must give a *root* a parent. Giving the
  element itself a new parent tears it, and everything below it, out of its old set.
- **Sizes belong to roots.** The stored size is only kept up to date for the root of each
  tree. After a union, the surviving root's size is the sum of the two.
- **Keeping the result of a find.** Which element is the root of a set is arbitrary, and it
  can change with the next union. Compare two fresh finds; do not compare with a root
  remembered from earlier.
- **No way back.** Sets can be merged but not split. The links record the result of the
  unions, not their history.
- **A recursive find** on a long chain can overflow the call stack. The loops used here
  cannot.

## In practice

Union-find answers "are these two connected yet?" while connections are being added one at a
time. Kruskal's algorithm for minimum spanning trees uses it to skip edges that would join
two nodes that are already connected. The same question arises when labelling the connected
regions of an image, and when a type checker unifies type variables.

Union by rank, which compares an upper bound on the trees' heights instead of their sizes,
is a common alternative with the same time bounds.
