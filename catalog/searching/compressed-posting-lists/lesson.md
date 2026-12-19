## The idea

A search engine keeps, for every word, a **posting list**: the sorted ids of the documents that
contain it. A query for two words intersects two lists. Lists for common words hold millions of
ids, so how they are stored and how they are intersected decide the speed of the engine. This topic
shows the three standard tricks on two small lists, each drawn as a table with the ids in its first
row. The words and ids are invented.

**1. Store gaps, not ids.** The ids are sorted, so the differences between neighbours (row `gap`)
are small numbers, and small numbers can be written in few bits. Two codes are compared:

- **Variable bytes** (row `vbyte bits`): seven bits of the number per byte, and one bit saying
  whether another byte follows. Any gap below 128 takes 8 bits; 140 takes 16.
- **Elias gamma** (row `gamma bits`): the number in binary, preceded by as many zeros as it has
  binary digits after the first. 1 is `1`, 5 is `00101`, 140 is `000000010001100`, 2⌊log₂ g⌋ + 1
  bits for gap g. The text **gamma stream** shows the codes written one after another (only its
  last 24 bits, so that a long list fits on screen): the zeros say how many digits to read next,
  so no separators are needed.

**2. Intersect by merging or by galloping.** *Merging* walks both lists with one position in each,
always advancing the smaller id (variable `comparisons`). *Galloping* takes each id of the shorter
list and looks for it in the longer one by an [exponential search](../exponential-search/): probe
1, 2, 4, 8 … places ahead until an id at least as large turns up, then binary search in the last
step (cells marked *Probed*, variable `probes`). Ids found in both are marked *In both*.

**3. Choose a container per block.** Roaring bitmaps split the id space into blocks of 2^b ids and
store each non-empty block in whichever form is smaller: a sorted **array** of the ids' offsets in
the block, b bits each, or a **bitmap** of 2^b bits, one per possible id. The table of
**containers** adds a row per non-empty block. Here b = 3: blocks of 8 ids, an array costs 3 bits
per id, a bitmap 8 bits, so a block with three or more ids becomes a bitmap. Real Roaring bitmaps
use blocks of 2^16 ids and 16-bit array entries, and switch at 4096 ids.

## Why it works

Gaps are small exactly where the list is long: n ids below N have an average gap of N/n. A code
whose length grows with log g therefore spends few bits on common words. Elias gamma spends 1 bit on
a gap of 1 and 7 bits on a gap of 8, but 15 bits on 140; variable bytes spends at least 8 bits on
anything, but never more than 8 below 128. In **A word in almost every document**, `data` has gaps of
1 and its 16 ids take 18 bits in gamma against 128 in variable bytes. In **A rare word with wide
gaps**, `yak`'s gaps are 20 to 110, and variable bytes wins, 40 bits to 57.

Merging is correct because an id smaller than the other list's current id cannot be in the other
list (that list is sorted and has passed it). Galloping relies on the same fact and adds that the
search for the next id can start where the last one ended. The probes needed to find a position d
places ahead are about 2 log₂ d, so a short list of m ids costs about m · 2 log₂(n/m) probes,
however long the other list is.

- **A rare word and a common one**: `dog` has 2 ids, `cat` 20. Merging makes 20 comparisons,
  galloping 13 probes, and the gap widens as `cat` grows.
- **Two lists of the same length**: merging needs 12 comparisons and galloping 12 probes. When every
  id of one list is near the next of the other, galloping saves nothing.

A container's choice is exact: both sizes are known once the block's ids are counted. In the rare-
and-common input, block 8-15 holds eight ids and is a full bitmap of 8 bits; the ten sparse blocks
are arrays of one or two offsets. Eleven containers hold `cat` in 44 bits; gamma needed 96 and 32-bit
ids 640. The block number of each container, which Roaring stores in a small index, is not counted.

## Cost

| Input | 32-bit ids | Variable bytes | Elias gamma | Containers | Merge comparisons | Gallop probes |
|---|---|---|---|---|---|---|
| **A rare word and a common one: galloping wins** | 640 | 160 | 96 | 44 | 20 | 13 |
| **Two lists of the same length: galloping saves nothing** | 256 | 64 | 38 | 24 | 12 | 12 |
| **A word in almost every document: gaps of 1, bitmaps** | 512 | 128 | 18 | 22 | 16 | 15 |
| **A rare word with wide gaps: variable bytes beat gamma** | 160 | 40 | 57 | 15 | 14 | 10 |

Sizes are for the first list, in bits. Merging costs O(n + m) comparisons; galloping
O(m log(n/m)), which is never much worse and is far better when m ≪ n. Decoding gamma reads one bit
at a time; variable bytes reads a byte at a time and is several times faster, which is why it, and
its relatives that decode whole blocks with vector instructions, are what engines actually use.

## Pitfalls

- **Gaps of zero.** Gamma cannot code 0. Ids start at 1 here, so the first gap is the first id;
  real codes store `gap − 1` or use a code that includes zero.
- **Random access.** A gap-coded list can only be read from the start. Engines store **skip
  pointers** or split lists into blocks of 128 ids with the first id of each block kept raw, so a
  galloping search can jump into the middle.
- **Galloping on equal lists.** It costs about the same as merging in comparisons but has worse
  branch behaviour; switch on the ratio of the lengths, as real systems do.
- **Tiny blocks.** With blocks of 8 ids the threshold between array and bitmap is two ids; the
  numbers here show the rule, not the savings at full scale.

## In practice

Lucene and other inverted-index engines store postings as gaps in blocks of 128, packed with a
fixed bit width per block (frame of reference, PForDelta) and decoded with vector instructions;
variable bytes is the classic simpler choice. Elias gamma and its relative Elias delta are used for
the term frequencies and positions that are mostly tiny. Roaring bitmaps (Chambi, Lemire, Kaser and
others, 2016) are used for filters and sets in search engines, analytical databases and data
formats, and add a third container type, runs of consecutive ids.

See [exponential search](../exponential-search/) and [two pointers](../two-pointers/) for the two
intersection strategies on their own, [bitsets](../../linear/bitset/) for the bitmap containers, and
[BM25](../../language-models/bm25/) for the scoring that runs over the intersected lists.
