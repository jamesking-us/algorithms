## The idea

Sometimes the data is larger than memory: a table of a billion rows, a month of logs. It
lives on disk, and disk has its own rules. Reading or writing it is thousands of times
slower than touching memory, and it is fast only when done in order, front to back. So the
cost of an algorithm here is the number of times it reads and writes the data, not the
number of comparisons it makes.

Merge sort fits those rules, because a merge reads its inputs front to back and writes its
output front to back. External merge sort has two phases.

1. **Make runs.** Read as much as memory holds, sort it there with any ordinary sort, and
   write it out. Each sorted memory-load is a **run**. On screen the load being read is
   labelled `chunk`, and it becomes the `1st run`, `2nd run` and so on.
2. **Merge runs.** Merge several runs at once into one longer run. Memory now holds only
   the front value of each run (`fronts`) and a small `output buffer`. The smallest front is
   moved to the buffer and replaced by the next value of its run. When the buffer is full it
   is written to the other disk. Repeat until one run is left.

`disk A` and `disk B` are the disk, and `memory` is all the memory there is. A run on disk
shrinks from the left as its values are read, and what has been consumed is dimmed. A slot
of `fronts` turns grey when its run is used up. `passes` counts the trips through the whole
data, and `disk I/O` the values read and written.

In **24 values, memory for 6: one 4-way merge** the first pass makes four runs and the
second merges all four at once: 2 passes.

## Why it works

After the first pass every run is sorted. During a merge, the front of each run is the
smallest value that run still has, so the smallest of the fronts is the smallest value not
yet written. Writing it next keeps the output sorted. When fronts are equal the one from the
earliest run is taken, so the sort is stable.

Memory never holds more than it can: a full load in the first pass, and one front per run
plus the buffer in a merge. That is also the limit on how many runs can be merged at once.
With memory for `M` values the fan-in can be at most `M - 1`, which leaves a buffer of one.

## Cost

Every pass reads every value once and writes it once. The first pass makes `⌈n / M⌉` runs,
and each merge pass divides the number of runs by the fan-in `k`:

**passes = 1 + ⌈log_k ⌈n / M⌉⌉**

| Input | Runs | Fan-in | Passes | Disk I/O |
|---|---|---|---|---|
| **24 values, memory for 6: one 4-way merge** | 4 | 4 | 2 | 48 read, 48 written |
| **The same, merging 2 runs at a time** | 4 | 2 | 3 | 72 read, 72 written |
| **Memory for 4: five runs, 3-way merges** (20 values) | 5 | 3 | 3 | 60 read, 60 written |
| **Already sorted: the same passes** | 4 | 4 | 2 | 48 read, 48 written |

Compare the first two: the same data and the same memory, but merging two runs at a time
costs a whole extra trip through the data. This is why external sorts merge as many runs at
once as memory allows. Then compare the first and third: less memory means shorter runs,
more of them, and a narrower merge.

The last row is the point about order. Sorted input needs half the comparisons (56 against
110), and exactly the same I/O. This algorithm does not notice that its input is sorted.

Finding the smallest front by scanning, as here, costs `k - 1` comparisons per value. That
is fine for 4 runs. For hundreds, the fronts are kept in a min-heap or a tournament tree,
which costs about `log₂ k`.

Real numbers make the case better than these toy ones. Disks are read in blocks of
thousands of values, so each front is really a block-sized input buffer, and I/O is counted
in blocks. With 1 GB of memory and 1 MB buffers, a merge can take about a thousand runs at
once, so a terabyte (a thousand 1 GB runs) is sorted in two passes. More than two is rare
in practice.

## Pitfalls

- **Counting comparisons.** They are almost free here. Count passes.
- **Reading one value at a time.** The picture moves single values between disk and memory.
  Done literally, with a disk request per value, that would be ruinously slow. Real fronts
  are buffers of a block or more.
- **A fan-in too wide for memory.** Every run being merged needs its own input buffer. Give
  each one too little and the disk spends its time jumping between runs.
- **Forgetting the disk space.** A merge pass needs room for its output while its input
  still exists: twice the data. Here the old runs are freed only after the pass.
- **A leftover run.** If the number of runs is not a multiple of the fan-in, the last group
  is smaller, and a group of one is copied without being merged at all. Real sorts plan the
  merges to avoid that.

## In practice

This is how a database sorts for `ORDER BY`, builds an index, or runs a sort-merge join when
the rows do not fit in its work memory. It is what Unix `sort` does with a large file: it
sorts chunks in memory, writes them to temporary files, and merges them, 16 at a time by
default. The merge step alone is the heart of log-structured storage engines such as
LevelDB and RocksDB, whose compaction merges sorted files into larger ones.

One refinement is worth knowing. **Replacement selection** builds the first runs with a heap
instead of sorting whole loads: it writes out the smallest value in memory and reads a new
one into its place, which can still join the current run if it is not smaller than the value
just written. Runs come out about twice the size of memory on random input, and input that
is already sorted comes out as a single run, with nothing left to merge.
