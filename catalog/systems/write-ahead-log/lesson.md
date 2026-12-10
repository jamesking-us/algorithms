## The idea

A database keeps its pages on disk and works on copies of them in memory, the **buffer**. Writing
every changed page to disk at every commit would be slow, and writing none until later would lose
committed work in a crash. **Write-ahead logging** (WAL) resolves this with an append-only **log**.
Before a page is changed in memory, a log record describes the change: its **log sequence number**
(LSN), the transaction, the page, and the value **before** and **after**. Two rules make the log
enough to rebuild everything:

1. **Write-ahead.** A page may be written to disk only after the log records of its changes. Each
   page carries a **page LSN**, the LSN of the last change applied to it, so the buffer manager knows
   how far the log must have been flushed first.
2. **Force the log at commit.** A transaction has committed once its commit record is on disk. Its
   pages may follow whenever convenient, or never before a crash.

On screen, the **log** table has one row per LSN, the **buffer** and **disk** tables hold the pages'
values and page LSNs, and `flushed to LSN` says how much of the log is on disk. A record or page
**Not on disk** exists only in memory. At the end of the run the machine crashes: the buffer and the
unflushed log tail vanish. Recovery, a simplified form of ARIES, then makes three passes over the log
that survived:

- **Analysis** fills the **transactions** table with each transaction's last LSN. Those with a commit
  record are **Committed**; the rest are losers, to be **Rolled back**.
- **Redo** loads the pages from disk and replays, in LSN order, every update whose LSN is above the
  page's LSN, including the losers' updates. ARIES calls this repeating history. A change the page
  already holds is **Already on disk** and skipped.
- **Undo** walks the log backwards and restores the before value of each loser update. Each undo is
  itself logged as a **Compensation** record, which takes the next free LSN.

## Why it works

After redo, the buffer is exactly as it was at the crash, minus the changes whose records were lost.
Those changes never reached disk, because the write-ahead rule kept their pages out until their
records were flushed. So the only work left is to remove the losers' changes, which undo does from
the before values. Committed changes are all there because their records, flushed at commit, precede
the commit record.

- **No page reached disk**: T1 commits, which flushes LSNs 1 to 4, including T2's update of page 3.
  T2's later update of page 2 is never flushed and is lost. Redo replays LSNs 1, 2 and 3; undo then
  restores page 3 to 50 and logs it as LSN 5, the slot the lost record had used.
- **An uncommitted change was written to disk early**: the buffer manager evicts page 2 while T2 is
  still running. The page holds LSN 2, which is not on disk, so the log is flushed first. After the
  crash the disk holds T2's 180. Redo sees page LSN 2 and skips LSN 2; undo puts back 200.
- **Page LSNs tell redo which to skip**: page 1 reached disk with T1's change but not T2's, and page 3
  reached disk with T3's uncommitted change. Redo skips LSNs 1 and 6, replays 2 and 4, and undo
  removes LSN 6.
- **The crash loses the log tail of an unfinished transaction**: T2's two updates never reached the
  log on disk, so by the write-ahead rule they never reached the pages either. Analysis does not
  even know T2 existed, and there is nothing to undo.

## Cost

During normal work, each update appends one small record, and each commit forces the log: one
sequential write, shared by every transaction that commits at the same moment (group commit). Pages
go to disk lazily and in any order. Recovery reads the log once per pass, so its cost grows with the
log since the last checkpoint; real systems take checkpoints so that analysis and redo can start
near the end of the log rather than at LSN 1.

## Pitfalls

- **Writing a page before its log records.** If page 2 reached disk and the crash then lost LSN 2,
  nothing would say what the old value was, and T2's change could not be undone.
- **Redoing without page LSNs.** An update is not always idempotent (adding 10 twice is not adding
  10 once), so redo must know whether the page already has the change.
- **Undoing without logging it.** A crash during recovery would redo the undone change and undo it
  again; compensation records make undo happen once. In full ARIES each one also points to the next
  record to undo, so the undo pass never repeats work.
- **Undo before redo.** Undo works on the state at the crash, which only redo reconstructs.

## In practice

Nearly every database with transactions uses a write-ahead log: PostgreSQL's WAL, MySQL InnoDB's
redo log, SQL Server, Oracle and SQLite's WAL mode. ARIES, published by Mohan and colleagues at IBM in
1992, added fuzzy checkpoints, a dirty-page table and a transaction table kept during normal work,
and undo-next pointers in compensation records. The same log, shipped over the network, is how
databases replicate: a standby replays the primary's WAL. File systems such as ext4 and NTFS journal
their metadata the same way.
