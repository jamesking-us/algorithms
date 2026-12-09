## The idea

A string stored in one block of memory is quick to read but slow to change: inserting a
word near the start of a long text moves everything after it, and joining two texts copies
both. A **rope** keeps a long string as a binary tree of short pieces instead, and changes
it by relinking the tree.

On screen:

- Each **leaf** holds one piece of the text, shown as the piece itself. Read the leaves
  from left to right and you read the whole string, which is also shown in the variable
  `text`.
- Each **internal node** has two children and shows its **weight**: the number of
  characters under its left child. The root of `Hello_my_name_is_Simon` built from six
  pieces shows 11, because `Hello_my_na` is to its left.
- `root` marks the rope, `cur` the node a lookup has reached, and `tail` a second tree
  that an operation is holding on to.

Everything is built from two operations:

- **Concatenate** two ropes: make one new node with the first rope as its left child and
  the second as its right. Its weight is the length of the first rope.
- **Split** a rope after its first i characters, into two ropes. Insert and delete are
  then a split or two followed by concatenations.

## Why it works

**The weights steer every walk down the tree.** To find character i, start at the root. If
i is less than the weight, the character is in the left subtree: go left. Otherwise skip
the whole left subtree: subtract the weight from i and go right. At a leaf, i is the
position inside its piece. In **Find a character: the weights steer the walk**, finding
character 10 goes left at the root (10 < 11), right at 6 (i becomes 4), right at 3 (i
becomes 1), and lands on `na`, whose character 1 is `a`. Watch `i` shrink as whole
subtrees are skipped.

**Concatenate: one new root, no text copied** joins `Hello_my_` with a rope built from
`na` and `me_i`, then with one built from `s` and `_Simon`. Each join adds a single node
above the two trees, and no leaf changes. Only the new node's weight has to be worked out:
the length of the left rope, found by adding the weights down its right side.

A split follows the same path as a lookup, and every node on it ends up in exactly one of
the two halves:

- If the cut is in the left subtree, the node belongs to the part after the cut. It keeps
  its right child, takes as its left child whatever of the left subtree comes after the
  cut, and its weight drops by i.
- If the cut is in the right subtree, the node belongs to the part before the cut. It
  keeps its left child and its weight, and takes as its right child whatever of the right
  subtree comes before the cut.
- If the cut falls exactly at the weight, the node is not needed: its left subtree is the
  first part and its right subtree the second.
- If the cut falls inside a leaf, the piece is replaced by two shorter leaves. This is the
  only text that is ever copied, and it is one short piece.

**Insert in the middle: one split and two concatenations** puts `name_` into
`Hello_my_is_Simon` at position 9. The split cuts the leaf `my_is` into `my_` and `is`,
leaving `Hello_my_` as the rope and `is_Simon` as `tail`. The new leaf is joined on, then
the tail. **Delete a range: two splits and one concatenation** removes characters 5 up to
13: a split at 13 sets aside `_is_Simon` as `tail`, a split at 5 cuts off the middle,
`_my_name`, whose nodes are freed, and the tail is joined back onto `Hello`.

## Cost

| Operation | Balanced tree | Worst case |
|---|---|---|
| Find a character | O(log n) | O(n) |
| Concatenate | O(log n) | O(n) |
| Split, insert, delete | O(log n) | O(n) |

Here n is the number of leaves. Each operation walks one path from the root, or a constant
number of them, doing a constant amount of work at each node, so its cost is the height of
the tree. Concatenation itself is a single new node, which is O(1); this version spends
its time computing the new weight by walking down the right side of the left rope. A rope
that also stores its total length in every node joins in O(1).

A delete also frees the nodes of the part it removes, which takes time in proportion to
that part; with a garbage collector, dropping the reference is enough. Space is O(n)
nodes, plus the text itself, which is never duplicated.

## Pitfalls

- **The tree is not kept balanced here.** Concatenation always adds a new root, so a rope
  built by appending one piece at a time becomes a chain that leans left, and every
  operation becomes O(n). Practical ropes rebalance when the depth grows too large, or
  use a balanced tree throughout.
- **The weight counts only the left subtree.** It is not the length of the whole subtree.
  When a cut passes to the right of a node its weight stays as it is; when it passes to
  the left, the weight must drop by the number of characters cut away.
- **Cuts at a boundary.** A cut exactly at a node's weight, or at the end of a leaf, needs
  no new leaf. Treating it like a cut inside a piece creates empty leaves.
- **Pieces that are too small.** One character per leaf makes the tree as large as the
  text and every lookup a long walk. Real ropes keep leaves of tens to thousands of
  characters and merge short neighbours, so that the tree only does the coarse work.
- **Characters are not bytes.** With UTF-8 text, the weight must count the same units as
  the positions the user asks for, or lookups land in the middle of a character.

## In practice

Ropes come from the Cedar programming environment at Xerox PARC, and were described as a
general-purpose replacement for strings by Boehm, Atkinson and Plass in 1995. GCC's C++ library still ships one as the extension
`__gnu_cxx::rope`. None of Python, C#, or Java has one in its standard library, though
.NET's `StringBuilder` is internally a linked list of chunks for the same reason: appending
without copying.

Text editors are the main users today. Editors written in Rust often use the `ropey`
crate, a rope kept balanced as a B-tree with large leaves. Visual Studio Code uses a
piece tree, a close relative in which the leaves refer to spans of the original file and of
an append-only buffer of added text, rather than holding text of their own.
