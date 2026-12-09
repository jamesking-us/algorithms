## The idea

A trie stores a set of words as a tree in which every link carries a letter. Starting at the
root and reading the letters along a path spells a string, so each node stands for one
string: the root for the empty string, its child along `c` for "c", that node's child along
`a` for "ca", and so on. Words that begin the same way share the nodes of their common
beginning. In **Insert six words**, "car", "card", "care" and "cat" all run through the same
`c` and `a`.

A node does not store its word; the path to it is the word. But a path existing is not
enough to say a word was stored, because one word can be the beginning of another. So every
node also carries a flag: **does a word end here?** On screen the flagged nodes are
coloured. Each node shows the letter of the link that leads to it, the root shows a dot, and
the tag `cur` shows how far the current walk has come.

## Why it works

The invariant: **a string is the beginning of some stored word exactly when the path that
spells it exists, and it is itself a stored word exactly when that path ends on a flagged
node.**

**Insert** follows the word's letters from the root, creates a node wherever a link is
missing, and flags the last node. Afterwards every beginning of the new word has a path, and
nothing else has changed.

**Searching for a word** follows the same letters without creating anything. If a link is
missing, the word is not stored, and neither is anything that starts with the letters read
so far. If the walk reaches the end of the word, the flag of the last node decides. **Search
for words** shows all three outcomes: "card" ends on a flagged node, "ca" ends on a node
without the flag, and "cab" finds no `b` below "ca".

**Searching for a prefix** is the same walk again, but reaching the end is already the
answer: the flag does not matter. In **Search for prefixes**, "ca" and "card" succeed and
"co" stops after one letter.

**A word inside a word** stores "team" and then "tea": no node is created, only a flag is
set. "teams" then adds one node, a second "tea" changes nothing, and the search for "te"
fails although its path exists.

## Cost

Let m be the length of the word. Every operation follows at most m links, so it takes O(m)
time, **however many words are stored**. A balanced search tree of n words needs about
log₂ n comparisons, each of which may read up to m letters. A hash table also reads all m
letters to compute the hash, but it cannot answer questions about prefixes.

The trie has one node for every distinct beginning of a stored word: never more than the
total number of letters, and fewer the more the words share. **Insert six words** stores 19
letters in 9 nodes below the root.

The cost that this count hides is inside each node, which must find a child by its letter.
An array with one slot per letter of the alphabet is fast but mostly empty; a small map per
node is compact but slower.

## Pitfalls

- **Leaving out the flag.** Without it, storing "car" would make "ca" look stored too.
- **Mixing up the two searches.** "Is this a word?" needs the flag; "does any word start
  with this?" must ignore it.
- **Memory.** With an array of 26 links in every node, a trie can take far more memory than
  the words written out one after another.
- **Removing a word** means clearing its flag and then removing only the nodes that no
  longer lead to any flagged node. Removing a node that still has children, or a flag of its
  own, destroys other words. This implementation does not remove.
- **The alphabet.** This trie expects lowercase letters. Capitals, accents and other scripts
  need either normalising first or a different way to store a node's children.

## In practice

Tries are used where the questions are about beginnings: completing a word as it is typed,
checking spelling, matching the longest known prefix of an address in a routing table.
Listing every stored word with a given prefix is a walk to the prefix's node followed by a
traversal of the subtree below it, which gives the words in alphabetical order if children
are taken in letter order.

Long chains of nodes with a single child waste memory, so practical versions often merge
each chain into one link labelled with several letters. That variant is called a radix tree
or compressed trie.
