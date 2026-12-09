## The idea

To find one pattern, **Knuth-Morris-Pratt** reads the text once. To find a thousand
patterns that way, it reads the text a thousand times. Aho-Corasick reads it once, however
many patterns there are, by doing to a whole set of patterns what Knuth-Morris-Pratt does
to one.

Three steps are on screen.

1. **A trie of the patterns.** Every pattern is inserted into a **trie**, so every node
   stands for a string: the letters on the way down to it, which is the beginning of at
   least one pattern. Nodes where a pattern ends are coloured.
2. **Failure links.** Each node gets a link to the node for the longest proper suffix of
   its string that is also in the trie. The picture has no room for another set of lines
   across the tree, so the link is written beside the node as a note: `→he` beside the node
   for `she` says that its failure link leads to the node for `he`. A node with no note
   falls back to the root. The links are made level by level; the tag `cur` is on the node
   being linked and `fall` walks to its target.
3. **The scan.** Pointer `i` moves along the text and `cur` moves in the trie. If the
   current node has a child for the next character, `cur` goes down to it. If not, `cur`
   follows failure links until some node has such a child, or it reaches the root. Whenever
   `cur` stands on a node where a pattern ends, that pattern has just been read: the bar
   `match` shows where, and `matches` lists what has been found.

One more link is needed, and **he, she, his, hers in "ushers"** shows why. After `ushe`,
`cur` is at the node for `she`, and `she` is reported. But `he` ends at the same place, and
`cur` is not on its node. The patterns that end here are exactly the pattern nodes that can
be reached from `cur` by failure links, so each node also keeps an **output link**: the
nearest such node. The tag `hit` follows the output links, here from `she` to `he`. In
**Patterns that end one another: four matches at one position**, reading `abcd` reports
`abcd`, `bcd`, `cd` and `d` one after another.

## Why it works

After each character, `cur` is the node for the longest suffix of the text read so far
that is in the trie.

Suppose that is true before a character `c` is read, and let `s` be the string of `cur`.
The longest suffix after reading `c` is some suffix of `s`, followed by `c`. The suffixes
of `s` that are in the trie are `s` itself, then the string of its failure link, then of
that node's failure link, and so on, from longest to shortest: this is what the failure
link means. The scan tries them in that order and stops at the first one that has a child
for `c`, so it finds the longest.

A pattern that ends at position `i` is a suffix of the text read so far, and it is in the
trie. So it is a suffix of the string of `cur`, which is the longest of those, and its
node is on the chain of failure links from `cur`. Nothing is missed, and since every node
on the chain is a suffix that really was read, nothing false is reported.

The links are built by the same argument, with a node's own string in place of the text:
the failure link of a node is found by starting from its parent's failure link and reading
the node's letter. That needs the links of shorter strings to exist already, which is why
they are made level by level.

## Cost

Write n for the length of the text, m for the total length of the patterns and z for the
number of matches.

| Phase | Time | Why |
|---|---|---|
| Trie | O(m) | One step for every pattern character |
| Failure links | O(m) for a fixed alphabet | Along any one pattern, the depth of the link's target rises by at most one per letter and every fall lowers it |
| Scan | O(n + z) | Each character moves `cur` down at most one level, and every fall moves it up at least one, so there are at most n falls in all |

The code here finds a node's children by trying all 26 letters, which a real
implementation replaces with an array or a map per node.

| Input | Text read once, plus falls | Knuth-Morris-Pratt, once per pattern |
|---|---|---|
| **he, she, his, hers in "ushers"** | 6 characters + 1 fall | 20 comparisons in 4 passes |
| **Patterns that end one another: four matches at one position** | 6 + 4 | 20 in 4 passes |
| **Overlapping matches: aba and bab in "ababab"** | 6 + 3 | 11 in 2 passes |
| **No match: falling back again and again** | 10 + 8 | 34 in 3 passes |

With four patterns the gain is small. It grows with the number of patterns: the left
column does not depend on it at all. The matches are a cost of their own: `a`, `aa` and
`aaa` in a long run of `a` occur about 3n times, and no algorithm can list them faster.

## Pitfalls

- **Reporting only the node you stand on.** Without output links, `he` inside `she` is
  missed. Walking the whole chain of failure links at every character finds it but spends
  time on nodes where nothing ends; the output link jumps straight to the next pattern.
- **Linking in the wrong order.** A depth-first walk reaches a deep node before the
  shorter strings its link depends on. Use a queue.
- **Linking a child of the root to itself.** A single letter's longest proper suffix is the
  empty string. Looking for the letter below the root finds the node itself, and the scan
  then never ends.
- **The same pattern twice.** A node here remembers one pattern. Remove duplicates first,
  or keep a list at each node.
- **Moving on in the text after a fall.** The character that caused the fall has not been
  used yet. It is tried again from each node on the way up, exactly as in
  Knuth-Morris-Pratt.

## In practice

This is the algorithm behind `grep -F` with a file of patterns, and behind programs that
look for many fixed strings at once: network intrusion detectors, virus scanners, word
filters, and tools that look for known sequences in DNA.

Production versions usually take one further step and fill in every missing child in
advance with the node the falls would lead to. The trie becomes a table with one entry per
node and character, the scan becomes one table lookup per character with no loop, and the
price is memory, which compact layouts such as double-array tries bring down again. For a
handful of patterns, vectorised methods that test several at once are faster still, and
libraries switch between the two.

With a single pattern the trie is a straight line, and the failure links are the failure
function of **Knuth-Morris-Pratt**. With the patterns replaced by a regular expression, the
same idea of following every possibility at once is **Regex via Thompson NFA**.
