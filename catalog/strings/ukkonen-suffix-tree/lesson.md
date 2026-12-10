## The idea

A **suffix tree** holds every suffix of a text as a path from the root. Links carry pieces of
the text rather than single characters, and a node exists only where paths part, so the
tree has at most 2n nodes. Each leaf ends one suffix and is named by where that suffix
starts. The `$` at the end of every input here occurs nowhere else, so no suffix can end in
the middle of another one, and every suffix gets a leaf of its own.

Ukkonen's algorithm (1995) builds the tree **online**: phase `i` reads the character at
position `i` (the pointer `i` on the text) and makes the tree hold every suffix of the text
read so far. Done naively, phase `i` would walk down from the root once for each of its
`i + 1` suffixes. Four ideas cut that to O(1) amortised work per phase.

1. **The global end.** A link is stored as two positions in the text, not as a string. A
   leaf's link runs to the shared variable `end`, so when `end` moves on, every leaf grows
   by one character at no cost. This is **rule 1**. The drawing has to relabel the leaf
   links at the start of each phase; the algorithm itself touches no leaf.
2. **Rule 3 ends a phase.** Suffixes are added longest first. If the next suffix is already
   in the tree, because the new character already follows the place where it ends, then so
   are all the shorter ones: the phase stops at once, and the tree stays *implicit*, with
   some suffixes ending inside links.
3. **The active point and the remainder.** Suffixes skipped by rule 3 still have to be added
   later. `remainder` counts them (the range `remainder` on the text shows them), and the
   **active point** `(node, edge, length)` says where the longest of them ends: `length`
   characters down the link out of `node` that starts with the character `edge`. The pointer
   `active` marks the node.
4. **Suffix links.** When the algorithm adds a suffix and moves to the next shorter one, it
   must find where that one ends. From an internal node standing for a string `cα`, the
   suffix link (the note `→B` beside a node) leads to the node for `α`. From the root, the
   algorithm just shortens the active length by one.

When the next suffix is missing, **rule 2** adds it. If the active point is at a node, a new
leaf hangs from the node. If it lies inside a link, the link is **split** there by a new
internal node, named A, B, C …, and the leaf hangs from that. Each internal node made in a
phase gets its suffix link from the next place the phase works at.

## Why it works

Within a phase the suffixes still to add form a contiguous run: the `remainder` shortest
suffixes not yet in the tree, longest first. The active point always marks where the longest
of them ends in the current tree, so adding it is a constant-time decision at one place.

Rule 3 is safe because the suffixes of a substring are substrings too: if `xα` followed by
the new character `c` is in the tree, so is `αc`, and so is every shorter one. Rule 1 is safe
because a leaf stays a leaf: a suffix that ended at a leaf before still ends at a leaf when the
text grows by a character.

The suffix links exist when they are needed. If a new internal node stands for `cα`, then
`cα` is followed in the text by two different characters, so `α` is as well, and the node for
`α` either exists already or is made in the very next step of the same phase. That is where
the pending link is set.

Following a link from `cα` lands at the node for `α`, but the active point may lie further
down. The **walk down** (skip and count) jumps a whole link at a time by comparing the active
length with the link's length, never reading the characters in between, because they are
known to match. In **abcabxabcd$: rule 3, splits, a walk down and a suffix link** phase 8
walks the active point from the root down to node A, `(A, -, 0)`, then rule 3 makes it
`(A, c, 1)`. In phase 9 the `d` forces a split below A, and the suffix link of A moves the
active point straight to `(B, c, 1)`, where the next split happens, without starting again
from the root.

## Cost

The key count is how often the active point moves. Each phase adds one to `remainder`, and
each leaf made takes one away, so at most n leaves are made in all. Each step down a link
in a walk down shortens the active length by at least one, and each phase lengthens it by at
most one, so the walks cost O(n) in total. Following a suffix link reduces the depth of the
active node by at most one. Together these give O(n) time for a fixed alphabet, and O(n)
space: at most n leaves and n − 1 internal nodes, each storing two numbers per link.

| Input | Characters | Phases ended by rule 3 | Internal nodes | Leaves |
|---|---|---|---|---|
| **abcabxabcd$: rule 3, splits, a walk down and a suffix link** | 11 | 5 | 5 | 11 |
| **banana$: three suffixes wait until $ adds them all** | 7 | 3 | 3 | 7 |
| **aaaa$: every phase ends at once, then $ splits a chain** | 5 | 3 | 3 | 5 |

In **banana$** phases 3, 4 and 5 end by rule 3: `a`, `an` and `ana` are already there, and
`remainder` climbs to 3. The `$` in phase 6 then adds four suffixes at once, splitting
`anana$`, `nana$` and `ana`. In **aaaa$** the same thing happens with a single letter, and the
splits make a chain of internal nodes, each linked by its suffix link to the one above it.

A naive construction, inserting each suffix from the root, takes O(n²) time; the explicit
labels as strings would take O(n²) space as well.

## Pitfalls

- **Storing labels as strings.** Copying the text into the links costs O(n²) space and
  defeats rule 1. Store positions; only a leaf's end is shared.
- **Forgetting the terminal.** Without a unique last character some suffixes end inside links
  and have no leaf; the tree is still implicit when the text runs out.
- **Walking down character by character.** The jump over a whole link is what keeps the time
  linear; comparing characters there is both slow and unnecessary.
- **Setting the suffix link too late or to the wrong node.** The node made last in a phase
  must be linked to the next place the phase works at, whether that is a new node, the active
  node when rule 2 hangs a leaf from it, or the active node when rule 3 stops the phase.
- **Updating the active point after rule 2 at the root.** There the next suffix is found by
  dropping one character: the active length shrinks by one and the active edge moves to the
  first character of the next suffix to add, `i − remainder + 1`.

## In practice

A suffix tree answers "does this pattern occur?" in time proportional to the pattern alone,
and supports the longest repeated substring, the longest common substring of several texts
and many other questions in linear time. It was the workhorse of string algorithms in
bioinformatics for decades. Its weakness is memory: twenty or more bytes per character
against four or so for a **Suffix array**, which with an **LCP array (Kasai)** answers most of
the same questions. In practice large indexes are usually suffix arrays or compressed
FM-indexes, and suffix trees appear where their structure is the point, as in teaching,
in some data compressors and in algorithms that need suffix links. The **Suffix automaton**
is the closest relative: built online in the same style, with links playing the same role.
