## The idea

A B-tree updates data where it lies, which means a random write to disk for every change. A
**log-structured merge tree** (O'Neil and others, 1996) never updates anything in place. It
collects writes in memory and writes them out in large sorted batches, and merges the batches
in the background.

Each column is a table, with its entries (`key: value`) stacked beneath it.

- **Write.** A put or delete goes into the **memtable** in memory, the column `mem`. A delete writes a
  **tombstone**, shown as `key: del`, because the old value may sit in a table on disk that
  cannot be changed.
- **Flush.** When the memtable is full, it is written out in key order as a new **sorted run**
  (an SSTable, `sst 1` to `sst 5`) and becomes the newest run of **level 0**. Runs are never
  modified once written.
- **Compact.** When level 0 already holds its limit of runs, they are merged with the run of
  level 1 into a new run that replaces them all; when level 1 grows past its size, it is merged
  into level 2 in the same way. `levels` lists which tables make up each level, newest first.
- **Read.** Look in the memtable, then in each run from newest to oldest, by binary search, and
  stop at the first match. `runs searched` counts the runs a lookup had to open.

## Why it works

The invariant is that newer data always lies in front of older data in the search order:
memtable, level 0 newest to oldest, level 1, level 2. So the first version a lookup finds is the
newest one, and it can stop there. In **Flush and read**, key 3 is in both runs; the lookup finds
31 in `sst 2` and never sees the 30 in `sst 1`. Key 4 was never written, and the lookup must
search the memtable and every run before it can say so.

A merge keeps the invariant. It walks the runs in key order, as merge sort does, and when the
same key appears in several runs it keeps the version from the newest run and drops the rest. In
**Compaction**, the old value 30 of key 3 disappears in the merge. A tombstone hides every older
version, so in **Deletes** the lookup of 2 stops at the tombstone in `sst 2`, although 20 is still
in `sst 1`. A tombstone can only be dropped when nothing older remains below it; here level 2 is
empty, so the merge into level 1 drops the tombstones together with the values they hide. In
**Cascade**, level 1 grows to 11 entries, more than its limit of 6, and is merged into level 2.

## Cost

Writes are cheap: an insert into the memtable, and later sequential writes of whole runs. Each
entry is rewritten once per level it passes through, so with levels growing by a factor of T the
total cost of a write is O(T log n) sequential work, amortised over many writes (**write
amplification**). Reads pay instead: a lookup for a missing key searches every run, O(r log n)
for r runs. Space holds old versions and tombstones until a merge removes them.

## Pitfalls

- **Searching oldest first,** or merging without regard to age, returns stale values.
- **Dropping a tombstone too early.** If an older value survives in a lower level, removing the
  tombstone brings the deleted key back to life.
- **Reads of missing keys.** Without help, every run is searched. Real systems keep a Bloom
  filter per run, so most runs that cannot hold the key are skipped without a disk read.
- **Falling behind on compaction.** If writes arrive faster than merges can absorb them, level 0
  fills with runs and reads slow down; real systems then stall writes.
- **The memtable is lost in a crash** unless every write is also appended to a log on disk first.

## In practice

LevelDB and RocksDB, Apache Cassandra, HBase, ScyllaDB and many time-series databases are built
on LSM trees, and so are the storage engines of CockroachDB and TiDB. They differ in the
compaction policy: **levelled** compaction, as here, keeps one run per level below level 0 and
favours reads; **tiered** compaction lets several runs pile up in each level and favours writes.
A real memtable is a skip list or balanced tree kept in key order; here it is drawn in arrival
order, and the flush takes its keys in order.
