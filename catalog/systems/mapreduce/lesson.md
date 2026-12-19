## The idea

MapReduce runs a computation over more data than one machine can hold by asking the
programmer for two small functions and doing everything else for them. **Map** reads one
piece of input and emits key-value pairs. **Reduce** gets one key with all the values
emitted for it and combines them. The framework splits the input, runs map tasks in
parallel, moves every pair to the reducer responsible for its key (the **shuffle**), sorts
each reducer's pairs so equal keys sit together, and runs the reduce tasks in parallel.

The example is counting words. Each of three documents is one map task (`M1` to `M3`), and
map emits `(word, 1)` for every word. The `split` text shows the document being mapped, with
the current word highlighted. A **partition function**, hash(word) mod R, picks the reducer:
the `shuffle` buckets are the R reducers, and each entry shows a word and its count. All
copies of a word land in one bucket, whichever task emitted them. When the maps are done,
each reducer sorts its pairs, adds up the counts of each word, and writes rows to the
`counts` table. The `tasks` table shows every task's input size, ticks per item, start and
finish, and the variables at the top give the end of the map phase and of the job.

Partitioning, the combiner, the sort and the reduce are the real mechanism. The cluster is
simulated: one worker per map task, time measured in ticks of one per word or pair, a worker
speed given in the input, and no machine failures. The hash is 32-bit FNV-1a.

## Why it works

Map and reduce each look at one piece at a time, so the framework can run as many copies as
it has machines and rerun any one that fails. The shuffle is what makes the reduce correct:
since the partition depends only on the key, every count for `the` reaches the same reducer.

- **word-count**: 17 words emit 17 pairs. Reducer 0 gets `the`, `on`, `a` and `saw`, 9 pairs;
  reducer 1 gets the other 8. The maps end at tick 6 and the slower reducer at 15.
- **combiner**: the same documents with a **combiner**, a reduce run inside each map task
  before the shuffle. `the` appears twice in each of the first two documents, so it leaves
  as `(the, 2)` once rather than twice. 14 pairs cross the network instead of 17, and the
  job ends a tick earlier. A combiner is only allowed because adding up counts can be done
  in any grouping.
- **skewed-key**: one name, `bot`, is 12 of the 21 words. All 12 pairs go to reducer 2, so
  it works for 12 ticks while the other two finish after 4 and 5. Adding reducers would not
  help: one key cannot be split.
- **straggler**: the worker running M3 is four times slower, so M3 would finish at tick 20
  while the others are done at 6. When only M3 is left, the master starts a **backup task**,
  a second copy on the idle worker that ran M1, which finishes at 11. The first copy to
  finish wins and the original is killed.

## Cost

Map and reduce work is linear in the input, spread over the workers. The shuffle moves every
emitted pair across the network once and each reducer sorts its share, O(p log p) for p
pairs, which in practice is often the most expensive step. The job takes as long as its
slowest map task plus its slowest reducer, which is why combiners, balanced partitions and
backup tasks matter more than the speed of the average task.

## Pitfalls

- **Skew.** A partition function balances the number of keys, not the number of pairs. A
  hot key makes one reducer the whole job, as in **skewed-key**. Fixes include salting the
  key into several sub-keys and merging the results, or a combiner where the operation
  allows it.
- **A combiner must not change the answer.** It may run zero, one or several times. Sums,
  counts and maxima are safe; an average is not, unless map emits (sum, count) pairs.
- **Map and reduce must be deterministic and free of side effects.** Backup copies and
  retries run the same task more than once, and the framework keeps only one result.
- **Backup tasks cost capacity.** The copy in **straggler** used an idle worker. On a busy
  cluster each backup delays someone else's task, so they are started only near the end of
  a phase.
- **The simulation is simple.** Real map tasks write their output to local disk and reducers
  fetch it, and a failed machine's finished map output has to be computed again.

## In practice

The model was published for indexing the web and inspired open-source frameworks that ran
batch processing on large clusters for a decade. Its successors keep the same ideas,
partitioned shuffles, combiners, speculative execution of stragglers, but chain many stages
in memory instead of writing to disk between each pair. **Orchestrator and workers** splits work
across agents with the same shape, and **Work stealing** is another answer to stragglers.
