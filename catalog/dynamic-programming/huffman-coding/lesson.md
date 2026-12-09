## The idea

A fixed-length code spends the same number of bits on every symbol. Six letters need three
bits each, however often each one occurs. A text takes fewer bits if the common letters get
short codes and the rare letters pay for it with long ones. Huffman's algorithm finds the
best such code.

Every symbol starts as a tree of its own: a single leaf whose weight is its frequency. The
small number beside each leaf is that frequency. The `pending` queue lists the trees still
to be joined as `node · weight`, lightest first. The leaves are numbered from 0 in the order
of the symbols, and each new node gets the next number.

One step repeats until a single tree is left: take the two lightest trees out of the queue,
hang them under a new node whose weight is their sum, and put that node back in the queue.
In **Six letters**, `f` (5) and `e` (9) are joined first into a node of weight 14, which
then waits in the queue like any other tree.

The codes are read off the finished tree. Going left is a 0 and going right is a 1, so the
path from the root to a leaf spells that symbol's code. Each leaf turns green as its code
replaces its frequency. Finally the message in `text` is written out in `code`, one symbol
at a time.

`bits` is the size of a text in which every symbol occurs as often as its frequency says,
and `fixed-length bits` is the size of the same text with equal-length codes: 224 against
300 for the six letters.

## Why it works

No code is the beginning of another, because symbols sit only at leaves. That is why the bits
in `code` need no separators: a decoder walks down from the root, emits a symbol when it
reaches a leaf, and starts again at the root.

The cost of a tree is the sum of frequency × depth over its leaves. Two facts make the greedy
choice safe.

First, in some best tree the two rarest symbols are siblings at the deepest level. If a
rarer symbol sat higher than a more common one, swapping the two could not make the text
longer. And a deepest leaf always has a sibling, since a node with one child could be
removed.

Second, once two siblings are fixed, treating their parent as a single symbol with the
combined frequency gives a smaller problem of the same kind. The cost of the full tree is
the cost of the smaller tree plus that combined frequency, a constant. So a best tree for
the smaller problem gives a best tree for the full one.

The second fact also shows on screen: `bits` equals the sum of the numbers in the inner
nodes, 14 + 25 + 30 + 55 + 100 = 224.

## Cost

With `n` symbols there are `n − 1` joins, each with two removals from the queue and one
insertion. With a binary heap that is **O(n log n)** time and **O(n)** space. If the
frequencies arrive sorted, two plain queues do the same work in O(n).

Encoding takes time proportional to the number of bits written. The six-letter code needs
2.24 bits per symbol on average, and no code of whole bits can do better. The theoretical
limit for these frequencies, the entropy, is about 2.22.

## Pitfalls

- **A single symbol.** Choose **A single symbol**: the tree is one leaf and the path to it
  is empty. A code of no bits cannot be counted by the decoder, so this version gives the
  lone symbol the code `0`.
- **Ties.** In **Eight letters** every weight ties with others. Different choices give
  different trees, all with the same total, but the decoder must build exactly the tree the
  encoder used. Here the older node wins a tie.
- **The tree must travel with the text.** The decoder needs the code table. For a short
  message the table can cost more than the saving.
- **Very uneven frequencies make very long codes.** In **Fibonacci frequencies** every join
  absorbs just one more leaf, so the tree is a chain and the rarest symbols get six bits.
  File formats limit the code length (Deflate allows 15 bits) and use a modified algorithm
  to respect the limit.
- **Whole bits only.** A symbol that occurs 99% of the time still costs one bit. Arithmetic
  coding and its relatives can spend a fraction of a bit.

## In practice

Deflate (zip, gzip, PNG) follows its dictionary stage with Huffman codes, and JPEG and MP3
use them for their final stage. HTTP/2 compresses header text with a fixed Huffman table.
These formats send only the code lengths and rebuild a *canonical* code from them, which is
smaller than sending the tree and settles the question of ties.

Newer compressors such as Zstandard keep Huffman coding for some of their data, because
decoding it is fast, and use arithmetic-style coders where fractions of a bit matter.

Taking the smallest item from a priority queue again and again is a pattern that returns in
Prim's and Dijkstra's algorithms.
