## The idea

Main memory is far slower than the processor, so the processor keeps a few recently used pieces of
memory in a small, fast **cache**. Memory moves in **blocks** of several neighbouring words (here 4
words; on real machines a 64-byte line), and the cache has room for a few blocks (here 4 lines).

Every address splits into three parts. The **offset** says which word inside the block, the **set**
says which group of lines the block may live in, and the **tag** is the rest, stored with the line to
say which block is there now. The `address` variable shows the split for the address being read. The
`memory` table lays out the words the program touches, one block per row and one offset per column,
and colours each word by what happened the last time it was read. How many lines a set has is the
cache's **associativity**:

- **direct-mapped**: one line per set. Each block has exactly one place to go.
- **2-way**: two lines per set; the block goes in either, and a miss replaces the one **least recently
  used** (LRU).
- **4-way**: here the whole cache is one set, so it is **fully associative**: any block anywhere.

All three caches read the same addresses. The `cache` table shows one of them (the input chooses
which): the tag in each line, the words it holds, and when it was last used. The `misses` table counts
each cache's hits and sorts every miss into one of the **three Cs**:

- **compulsory**: the block was never read before. No cache could have had it.
- **capacity**: a fully associative cache of the same size would also have missed. The program simply
  uses more blocks than fit.
- **conflict**: the fully associative cache still holds the block; this cache lost it only because
  too many blocks map to the same set.

The model is real in its address arithmetic, LRU replacement and classification. It is tiny on
purpose: four lines of four words, reads only, no timing, and one level of cache.

## Why it works

Programs touch memory with **locality**: soon after using a word they use the words next to it
(spatial locality) and use it again (temporal locality). A block brings in the neighbours for free,
and keeping recent blocks catches the reuse.

- **row-order** reads a matrix of 8 rows by 4 columns in the order it is stored. Each block costs one
  compulsory miss and then gives three hits: 24 hits of 32 in every cache.
- **column-order** reads the same matrix down the columns. Consecutive reads are 4 words apart, so each
  touches a different block, and a column touches all 8 blocks before coming back. With only 4 lines
  the block is always gone by then: 8 compulsory misses, then 24 capacity misses, **no hits at all**,
  whatever the associativity. Same data, same work, a different loop order.
- **stride** reads three addresses 16 words apart, exactly the size of the cache. All three blocks map
  to set 0 of the direct-mapped cache and to set 0 of the 2-way cache, and push each other out every
  time: conflict misses, 0 hits. The 4-way cache holds all three and hits 12 times of 15.
- **working-set** loops over five blocks with a cache of four. Fully associative LRU always throws out
  the block that is needed next, so it never hits. The direct-mapped cache, which is "worse", keeps
  three of the five blocks in sets nobody else uses and gets 9 hits; the 2-way cache gets 6.

## Cost

A lookup compares the tag with every line of one set, in parallel in hardware, so a hit costs the same
whatever the associativity: about one to four cycles for the first level of a real cache. A miss costs
the trip to the next level, or about a hundred times longer from main memory. More ways cost more
comparators, more energy per access and a slower hit, which is why first-level caches stop at around 8
to 12 ways and fully associative designs are kept for very small structures.

The simulation itself is O(ways) per access per cache.

## Pitfalls

- **Loop order matters more than it looks.** **row-order** and **column-order** do identical work and
  differ by a factor of four in misses here; on large matrices the gap is larger.
- **Power-of-two strides** are the classic source of conflict misses: arrays whose rows are a power of
  two long put every element of a column in the same set. Padding each row by one block fixes it.
- **LRU is not always best.** A loop slightly larger than the cache is LRU's worst case
  (**working-set**). Real caches use cheaper approximations of LRU, and some add randomness or insert
  new blocks at low priority precisely to survive such loops.
- **The three Cs depend on the reference cache.** "Capacity" here means "a fully associative LRU cache
  of the same size would also miss". That is a convention, not a property of the program, and with LRU
  a fully associative cache can even miss where a direct-mapped one hits, as **working-set** shows.
- **This is a toy.** Real caches handle writes (write-back with dirty bits), several levels, prefetching
  and many cores, and their timing depends on much more than the hit count.

## In practice

Every processor has two or three levels of cache: small, fast first-level caches per core and a larger
shared last level. The address split, sets, ways and an LRU approximation are as shown here. Mark
Hill's three-C classification is the standard way to reason about misses, and cache-aware code (loop
interchange, blocking a matrix into tiles, padding arrays) is the everyday use of it. The same idea at
other scales appears in **LRU cache** and **Page replacement (FIFO, LRU, optimal)**, where the
"blocks" are keys or pages and the "cache" is a hash map or main memory.
