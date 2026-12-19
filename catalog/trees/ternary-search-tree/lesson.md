## The idea

A trie gives every node one link per letter of the alphabet. That makes each step a direct
lookup, but most of those links are empty, and with a large alphabet the empty links take most
of the memory. A ternary search tree keeps the trie's idea, one node per letter of a stored
prefix, with only three links per node:

- `<` leads to a letter that comes earlier in the alphabet, in the **same** position of a word;
- `=` leads to the **next** letter of the words that have this letter here;
- `>` leads to a letter that comes later, in the same position.

The letters that can appear in one position, after a given prefix, form a small binary search
tree joined by `<` and `>` links. Following `=` moves on to the next position. On screen, each
node of `tree` shows its letter and each link its name. A node where a stored word ends is
marked *Final*.

A search compares the current letter of the word with the letter in the node (the node
flashes as it is read) and follows the matching link. On `<` or `>` it stays on the same
letter of the word; on `=` it moves to the next one, shown as `letter`. A word is found when
its last letter matches at a node marked as a word end.

In **Insert seven words: the letters in one position form a small search tree**, "she",
"sells" and "sea" share their first node, `s`. Under its `=` link, `h` and `e` sit side by
side as a tiny search tree for the second letter. "by" and "the" hang off `s` by `<` and `>`,
because their first letters come before and after `s`.

## Why it works

Every stored word is spelled by the `=` links along its path: a `<` or `>` link changes the
letter being tried for a position without consuming a letter of the word. So the path of a
word is unique, and within one position the `<`/`>` links keep the order of a binary search
tree. Search is then a binary search for each letter in turn.

Insertion follows the same path and creates nodes where a link is missing. It never moves an
existing node, so all earlier paths stay valid. A word that is a prefix of another, like "do"
and "dog", only needs its last node marked.

For **Prefix search: find the prefix, then visit everything below its = link in order**, every
word that starts with "ca" ends either at the node reached by the prefix's last letter or
somewhere below that node's `=` link. An in-order walk of that subtree, taking for each node
its `<` side, the node, its `=` side and its `>` side, lists them in alphabetical order. Words
found are marked *Answer* and listed in `found`.

## Cost

| Operation | Time |
|---|---|
| Search or insert a word of length m | O(m + the `<`/`>` steps), about O(m + log n) on random data |
| Prefix search | the search, plus the size of the subtree listed |
| Space | one node per letter of a stored prefix, three links each |

The `<`/`>` steps are where the order of insertion matters. Each position is a binary search
tree, and binary search trees built from sorted keys are chains. **Words in sorted order: the
first letters make a chain of > links** shows it: to find "fox", the search passes `a`, `b`,
`c`, `d` and `e` first. Inserting in random order, or the median first, keeps those trees
shallow.

## Pitfalls

- **Treating `<` and `>` as consuming a letter.** Only `=` moves to the next letter of the
  word. Advancing on every link finds the wrong words.
- **A word that is only a prefix.** In **Search: a hit, a prefix that is not a word, and two
  misses**, the search for "ca" ends at a node, but no word ends there, so "ca" is not stored.
- **The empty string.** It has no letter to put in a node. Store it with a separate flag, or
  disallow it as here.
- **Sorted input.** As above, it builds long `<`/`>` chains. Shuffle the words first, or
  insert the middle word of a sorted list first, recursively.

## In practice

Ternary search trees suit dictionaries over large alphabets where a full trie would waste
memory: autocompletion, spell checking, and near-neighbour searches such as "every word within
one letter of this one", which branch into the `<` and `>` sides where needed. They also
answer prefix queries and give the words in sorted order, which a hash table cannot.

Bentley and Sedgewick described them in 1997, and Sedgewick's textbooks use the sentence in
**Insert seven words** as their running example. None of the eight languages here has one in its standard library. Where memory is
the concern, a radix tree (a trie whose single-child chains are merged) is the main
alternative; where speed matters more than order, a hash set of words is simpler.
