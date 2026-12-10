## The idea

With locks, a reader must wait for a writer that holds the row, and a writer for every reader.
**Multiversion concurrency control** (MVCC) removes that waiting by never overwriting data. A write
creates a new **version** of the row, and old versions stay until no one can need them. Each version
carries the time range in which it is the row's value: **begin**, the commit time of the transaction
that wrote it, and **end**, the commit time of the one that replaced it (empty while it is current).

This topic shows **snapshot isolation**, the form of MVCC most databases use:

- A transaction starts by taking a **snapshot**: the current `clock`, the time of the last commit.
- A read of a key returns the version whose range contains the snapshot: `begin <= snapshot < end`.
  Later commits are invisible, so the transaction sees the database as it was when it started.
- Writes are kept with the transaction (the **key** columns of its row in the **transactions** table)
  until commit, so no one else sees them.
- At commit, the clock ticks. Each key written gets a new version from that time on, and the version
  it replaces ends then. But if some key already has a version that began after this transaction's
  snapshot, another transaction wrote it concurrently and committed first: this one **aborts**. This
  rule is called **first committer wins**.
- **Vacuum** frees versions that no transaction can see: an ended version is garbage unless a
  running transaction's snapshot falls inside its range. Freed **slots** are reused by later versions.

The **versions** table is the storage: each slot holds a key, a value and the version's range. A
version being read is marked **Read**. In the transactions table, a **Running** transaction shows its
snapshot; it ends **Committed**, with its commit time, or **Aborted**.

## Why it works

A snapshot never changes: versions are only added with begin times later than every running
snapshot, and an ended version is kept as long as a running snapshot falls in its range. So every read
in a transaction sees the same consistent state, the one committed at its snapshot time.

- **A reader keeps seeing its snapshot**: T1 starts at time 0. T2 writes key 1 = 80 and commits at
  time 1. T1 reads key 1 before and after that commit and gets 100 both times, from slot 1, whose range
  became `[0, 1)`. T3, starting at time 1, reads 80.
- **Two transactions update the same key**: T1 and T2 both read 100. T1 adds 30 and commits first.
  T2's commit finds a version of key 1 that began at 1, after its snapshot 0, and aborts. Without
  that check T2's 80 would overwrite T1's 130: a **lost update**.
- **A long reader keeps one old version alive**: T1 starts at time 0 and stays open while T2 and T3
  each write key 1. Vacuum frees slot 3, the version valid `[1, 2)`, which no snapshot falls in, but
  keeps `[0, 1)` for T1, which then reads 100 from it. T4's new version of key 2 reuses slot 3. Once
  T1 has finished, the next vacuum frees slots 1 and 2: key 1's first version and the version of
  key 2 that T4 replaced.
- **Each writes a different key**: think of two doctors on call, keys 1 and 2, where at least one
  must stay on. T1 and T2 both see both on call, and each takes one off. They write different keys,
  so first committer wins does not stop them, and both commit: T3 sees no one on call. This is
  **write skew**. No serial order of T1 and T2 could produce it, so snapshot isolation is weaker than
  serializability.

## Cost

Reads never block and are never blocked. A read must find the right version: here by scanning the
slots, in real systems by following a chain of versions from newest to oldest, so a key with many
versions costs more to read. Every update writes a whole new version, and old versions take space
until vacuum runs. A single long-running transaction can keep every version since its snapshot
alive, which is why databases warn about idle open transactions.

## Pitfalls

- **Assuming snapshot isolation is serializable.** Write skew, as in the last input, passes every
  check. PostgreSQL's SERIALIZABLE level adds tracking of read-write dependencies to catch it; an
  application can also lock explicitly (`SELECT ... FOR UPDATE`) or write the rows it read.
- **Freeing by age alone.** Vacuum must ask whether any running snapshot can still see a version,
  not how old the version is.
- **Reading at the wrong time.** A transaction that took a fresh snapshot for every statement would
  see other transactions' commits mid-way (that is READ COMMITTED, a different level).
- **Aborting the wrong writer.** First committer wins aborts the transaction that commits second.
  Many systems instead apply **first updater wins**: the second writer to touch a row waits, and
  aborts if the first commits. The effect on correctness is the same.

## In practice

PostgreSQL keeps versions in the table itself, stamped with the ids of the creating and deleting
transactions, and runs VACUUM to reclaim them, much as shown here. Oracle and MySQL InnoDB update rows
in place and rebuild old versions from undo records. SQL Server keeps versions in tempdb. Microsoft's
Hekaton engine and many newer databases (CockroachDB, TiDB, Spanner) stamp versions with begin and
end timestamps as in this topic. Git and copy-on-write file systems such as ZFS use the same idea:
never overwrite, and keep what someone may still read.
