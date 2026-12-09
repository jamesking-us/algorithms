## The idea

A trie spends one node on every letter. Where words share nothing, that is a long chain of
nodes with one child each, and every one of them only passes a single letter on. A radix
tree, also called a compressed trie, removes those chains: **a link carries a string, not
a letter, and a node with a single child is merged with it.**

What is left is a node only where something happens:

- where a word **ends**, or
- where two or more words **part**.

The links out of one node all start with different letters, so the first letter of the
rest of the word still decides which way to go, as in a trie. The difference is that the
whole label of the link must then match.

On screen the letters of a link are written beside it. A node shows only a dot: its string
is what the links from the root down to it spell. A node where a word ends is coloured.
The variable `matched` shows the word being handled, with a bar after the letters that
have been matched so far: `te|am` means "te" is matched and "am" is still to come.

## Why it works

The invariant is the trie's, read along links instead of letters: **a string is the
beginning of a stored word exactly when it can be spelled from the root, ending at a node
or part of the way along a link; it is a stored word exactly when it ends at a coloured
node.**

Comparing the rest of the word with a link's label has three outcomes, and every operation
is a decision about what to do in each.

1. **The whole label matches.** Go to the node below and continue with what is left.
2. **The word runs out inside the label.** The word is the beginning of something stored,
   but there is no node here.
3. **The two part inside the label**, or no link starts with the next letter at all. Nothing
   stored begins this way.

**Insert** has to make room in cases 2 and 3, and it does so by **splitting the link**: a
new node is put on it after the letters that matched, the link above the new node keeps
those letters, and the link below keeps the rest. **Build from five words** shows each
kind. "test" is one link from the root. "team" agrees with it on "te" and then parts, so
the link becomes "te" with "st" below it, and "am" hangs beside "st". "toast" parts from
"te" after a single letter, which splits again: "t", with "e" and "oast" below. "tea" runs
out inside "am": the link is split into "a" and "m" only to make a node that can be
coloured. "toaster" reaches the end of "toast" at a node and needs no split, only a new
link "er".

During a split the new node first appears on its own. The old lower node is hung under
it, then taken off its old parent, and then the new node is hung in its place.

A split never moves a word. Every node keeps the string it spelled before; the tree only
gains a node in the middle of a link, and at most one leaf. That is why an insert creates
at most two nodes however long the word is.

**Lookup** creates nothing, so the three outcomes are answers. **Look up words** has all of
them. "card" matches "ca", "r" and "d" whole and ends on a coloured node. "cord" parts from
"ca" after one letter: a miss decided inside a link, without reaching any node. "ca" ends
exactly at a node, but one that is not coloured: it is where "car" and "cat" part, not a
word. And "d" runs out inside the link "do", where there is not even a node to ask.

A **prefix query** wants every word that starts with the given letters. Here outcome 2 is
a success: if the prefix ends inside a link, every word at or below the node under that
link starts with it. **Prefix queries** walks down once and then visits the subtree,
taking links in alphabetical order, which lists the words in order. For "car" that is the
node itself and its two children. For "d" the walk ends inside "do", and the subtree under
it gives "do" and "dog". For "co" the walk parts from "ca" and nothing is found.

## Cost

Let m be the length of the word and n the number of stored words.

| Operation | Letters compared | Nodes visited |
|---|---|---|
| Lookup, insert | at most m | at most m, usually far fewer |
| Prefix query | at most m, then the subtree | the path and the subtree |

The time is O(m), as for a trie, and independent of n. What changes is the space. A trie
has a node for every distinct beginning of every word: up to the total number of letters.
A radix tree has at most one node for each word and one for each place where words part,
so **at most 2n nodes, whatever the length of the words**. The five words of **Build
from five words** take 12 nodes below the root in a trie and 7 here.

The saving depends on the words. **A word inside a word** uses the word list of the trie
topic: "team", "tea", "teams". The trie needed five nodes below the root and this tree
needs three. But where the trie stored "tea" by setting a mark on a node it already had,
this tree has to split a link to get a node to mark.

A lookup can fail early, at the first link that does not match, which is the O(1) best
case.

## Pitfalls

- **Treating "ran out inside a link" the same everywhere.** For a lookup it is a miss, for
  a prefix query a hit, for an insert a split. Code that walks letter by letter in a trie
  cannot be reused without deciding this.
- **Splitting in the wrong order.** The lower node must be attached under the new node
  before its old link is removed, or the subtree is lost.
- **Forgetting the index by first letter.** After a split the link above still starts
  with the same letter but is shorter, and the link below starts with a new letter. Both
  entries must be updated.
- **Removing without merging.** Taking a word out can leave a node that ends no word and
  has one child. It must be merged with that child by joining the two labels, or the tree
  slowly turns back into a trie. This implementation does not remove.
- **Copying labels.** Storing each label as its own string is simple but wasteful. Real
  implementations keep a position and a length into a stored key instead.
- **The empty word** would end at the root, which has no link above it to split. Words here
  are not empty.

## In practice

Radix trees are used where keys are long and share beginnings. Routing tables find the
longest stored prefix of an IP address with one; the BSD routing table was the classic
example. Routers in web frameworks match URL paths with one. Redis uses one inside
its streams. The adaptive radix tree, with nodes that
change size with the number of children, is the main index of several in-memory databases.

**PATRICIA**, the original from 1968, works on bits instead of letters: every node has two
children and stores only the number of the bit to test, and the key itself is checked once
at the leaf. Ethereum stores its state in a Merkle Patricia trie, a radix tree in which
every node is also named by the hash of its contents; the Merkle tree topic shows that
half of the idea.
