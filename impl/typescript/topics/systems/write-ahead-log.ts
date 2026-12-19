// Write-ahead logging with ARIES-style recovery, simplified: every change to a page is first described
// by a log record (its log sequence number, transaction, page, and the value before and after), and the
// log must reach disk before the page does, and before a commit returns. After a crash, recovery reads
// the log on disk three times: analysis finds the transactions that never committed, redo repeats every
// logged change the disk pages lack, and undo rolls back the uncommitted ones, logging each step.
import type { TracedGrid, Tracer } from '#algoviz';

const TXN = 0; // the columns of the log
const PAGE = 1;
const BEFORE = 2;
const AFTER = 3;
const VALUE = 0; // the columns of the buffer and the disk
const PAGE_LSN = 1;
const LAST_LSN = 0; // the column of the transactions table
const UPDATE = 0; // kinds of log record
const COMMIT = 1;
const COMPENSATION = 2;
const FLUSHED_MARK = ['idle', 'done', 'target']; // how a record of each kind is marked once it is on disk

class Database {
  private readonly t: Tracer;
  private readonly pages: number; // pages are numbered from 1
  private readonly log: TracedGrid;
  private readonly buffer: TracedGrid;
  private readonly disk: TracedGrid;
  private readonly kind: number[]; // by LSN; LSNs start at 1
  private nextLsn = 1;
  private flushed = 0; // the log is on disk up to this LSN

  constructor(t: Tracer, values: number[], logSize: number) {
    this.t = t;
    this.pages = values.length;
    const pages = Array.from({ length: this.pages }, (_, p) => `page ${p + 1}`);
    this.log = t.table('log', [], ['txn', 'page', 'before', 'after']); // grows a row per new LSN
    this.buffer = t.table('buffer', pages, ['value', 'page LSN']); // pages in memory
    this.disk = t.table('disk', pages, ['value', 'page LSN']);
    this.kind = new Array<number>(logSize + 1).fill(UPDATE);
    t.set('flushed to LSN', this.flushed);
    for (let p = 0; p < this.pages; p++) {
      this.disk.set(p, VALUE, values[p]);
      this.disk.set(p, PAGE_LSN, 0);
      this.buffer.set(p, VALUE, values[p]);
      this.buffer.set(p, PAGE_LSN, 0);
    }
  }

  // -- normal processing ---------------------------------------------------------------

  /** Add a record to the log tail in memory and return its LSN. A commit has no page, and a
   * compensation record no before value. */
  private append(kind: number, txn: number, page: number, before: number, after: number): number {
    const lsn = this.nextLsn;
    this.nextLsn += 1;
    this.kind[lsn] = kind;
    if (lsn > this.log.rows()) {
      // a slot freed by a crash is reused
      this.log.addRow(`LSN ${lsn}`);
    }
    this.log.set(lsn - 1, TXN, txn);
    if (kind !== COMMIT) {
      this.log.set(lsn - 1, PAGE, page);
      if (kind === UPDATE) {
        this.log.set(lsn - 1, BEFORE, before);
      }
      this.log.set(lsn - 1, AFTER, after);
    }
    this.log.mark(lsn - 1, TXN, 'frontier');
    return lsn;
  }

  /** Log the change, then make it in the page in memory, stamped with the record's LSN. */
  update(txn: number, page: number, value: number): void {
    const before = this.buffer.get(page - 1, VALUE);
    const lsn = this.append(UPDATE, txn, page, before, value);
    this.buffer.set(page - 1, VALUE, value);
    this.buffer.set(page - 1, PAGE_LSN, lsn);
    this.buffer.mark(page - 1, VALUE, 'frontier'); // dirty: newer than the disk
  }

  /** A transaction has committed once its commit record is on disk. */
  commit(txn: number): void {
    const lsn = this.append(COMMIT, txn, 0, 0, 0);
    this.t.note(
      `T${txn} commits: its commit record, LSN ${lsn}, must be on disk before the commit returns, ` +
        'so the log is flushed',
    );
    this.flush(lsn);
  }

  /** Write the log tail to disk, up to and including LSN `upto`. */
  private flush(upto: number): void {
    for (let lsn = this.flushed + 1; lsn <= upto; lsn++) {
      this.log.mark(lsn - 1, TXN, FLUSHED_MARK[this.kind[lsn]]);
    }
    this.flushed = upto;
    this.t.set('flushed to LSN', this.flushed);
  }

  /** The buffer manager writes a page to disk, perhaps with uncommitted changes in it. The
   * write-ahead rule: first the log, up to the page's LSN. */
  writePage(page: number): void {
    const pageLsn = this.buffer.get(page - 1, PAGE_LSN);
    if (pageLsn > this.flushed) {
      this.t.note(`Page ${page} holds the change of LSN ${pageLsn}, which is not on disk yet: the log goes first`);
      this.flush(pageLsn);
    }
    const value = this.buffer.get(page - 1, VALUE);
    this.disk.set(page - 1, VALUE, value);
    this.disk.set(page - 1, PAGE_LSN, pageLsn);
    this.buffer.mark(page - 1, VALUE, 'idle');
  }

  /** Memory is lost: the buffer and the log tail that was never flushed. */
  crash(): void {
    const lost = this.nextLsn - 1 - this.flushed;
    if (lost === 0) {
      this.t.note('Crash: the pages in memory are lost. Every log record had reached disk');
    } else if (lost === 1) {
      this.t.note('Crash: the pages in memory are lost, and so is the one log record never flushed');
    } else {
      this.t.note(`Crash: the pages in memory are lost, and so are the ${lost} log records never flushed`);
    }
    for (let lsn = this.flushed + 1; lsn < this.nextLsn; lsn++) {
      for (const column of [TXN, PAGE, BEFORE, AFTER]) {
        this.log.clear(lsn - 1, column);
      }
      this.log.mark(lsn - 1, TXN, 'idle');
    }
    this.nextLsn = this.flushed + 1; // the log goes on from the end of what is on disk
    for (let p = 0; p < this.pages; p++) {
      this.buffer.clear(p, VALUE);
      this.buffer.clear(p, PAGE_LSN);
      this.buffer.mark(p, VALUE, 'idle');
    }
  }

  // -- recovery ------------------------------------------------------------------------

  /** Scan the log on disk: find each transaction's last record, and whether it committed. Return
   * which transactions are losers, that must be rolled back. */
  analysis(transactions: number): boolean[] {
    const table = this.t.table(
      'transactions',
      Array.from({ length: transactions }, (_, n) => `T${n + 1}`),
      ['last LSN'],
    );
    const seen: boolean[] = new Array<boolean>(transactions + 1).fill(false);
    const committed: boolean[] = new Array<boolean>(transactions + 1).fill(false);
    for (let lsn = 1; lsn <= this.flushed; lsn++) {
      const txn = this.log.get(lsn - 1, TXN);
      seen[txn] = true;
      table.set(txn - 1, LAST_LSN, lsn);
      if (this.kind[lsn] === COMMIT) {
        committed[txn] = true;
        table.mark(txn - 1, LAST_LSN, 'done');
      }
    }
    const losers = seen.map((s, txn) => s && !committed[txn]);
    const names: string[] = [];
    for (let txn = 1; txn <= transactions; txn++) {
      if (losers[txn]) {
        names.push(`T${txn}`);
      }
    }
    for (let txn = 1; txn <= transactions; txn++) {
      if (losers[txn]) {
        table.mark(txn - 1, LAST_LSN, 'rejected');
      }
    }
    if (names.length === 1) {
      this.t.note(`Analysis: ${names[0]} never committed, so its changes must be rolled back`);
    } else if (names.length > 0) {
      this.t.note(`Analysis: ${names.join(', ')} never committed, so their changes must be rolled back`);
    } else {
      this.t.note('Analysis: every transaction in the log committed, so nothing will be rolled back');
    }
    return losers;
  }

  /** Repeat history: reapply every logged change, by winners and losers alike, unless the page on
   * disk already has it, which its page LSN tells. */
  redo(): void {
    for (let p = 0; p < this.pages; p++) {
      const value = this.disk.get(p, VALUE);
      const pageLsn = this.disk.get(p, PAGE_LSN);
      this.buffer.set(p, VALUE, value);
      this.buffer.set(p, PAGE_LSN, pageLsn);
    }
    for (let lsn = 1; lsn <= this.flushed; lsn++) {
      if (this.kind[lsn] === COMMIT) {
        continue;
      }
      const page = this.log.get(lsn - 1, PAGE);
      const pageLsn = this.buffer.get(page - 1, PAGE_LSN);
      if (pageLsn >= lsn) {
        this.log.mark(lsn - 1, TXN, 'visited');
        this.t.note(
          `Page ${page} has page LSN ${pageLsn}: the change of LSN ${lsn} reached disk ` +
            'before the crash, so redo skips it',
        );
        continue;
      }
      const after = this.log.get(lsn - 1, AFTER);
      this.buffer.set(page - 1, VALUE, after);
      this.buffer.set(page - 1, PAGE_LSN, lsn);
      this.buffer.mark(page - 1, VALUE, 'frontier');
      this.log.mark(lsn - 1, TXN, 'path');
    }
  }

  /** Roll back the losers' changes, newest first, logging each as a compensation record. */
  undo(losers: boolean[]): void {
    for (let lsn = this.flushed; lsn > 0; lsn--) {
      if (this.kind[lsn] !== UPDATE) {
        continue;
      }
      const txn = this.log.get(lsn - 1, TXN);
      if (!losers[txn]) {
        continue;
      }
      const page = this.log.get(lsn - 1, PAGE);
      const before = this.log.get(lsn - 1, BEFORE);
      const clr = this.append(COMPENSATION, txn, page, 0, before);
      this.buffer.set(page - 1, VALUE, before);
      this.buffer.set(page - 1, PAGE_LSN, clr);
      this.buffer.mark(page - 1, VALUE, 'frontier');
      this.log.mark(lsn - 1, TXN, 'rejected');
      this.t.note(
        `Undo LSN ${lsn}: page ${page} gets back ${before}, and LSN ${clr} records that, ` +
          'so a crash during recovery never undoes it twice',
      );
    }
    if (this.nextLsn - 1 > this.flushed) {
      this.flush(this.nextLsn - 1);
    }
  }
}

type Op = ['update', number, number, number] | ['commit', number] | ['write', number];

/** Run the operations, crash, recover, and return the database. An operation is ["update", T, page,
 * value], ["commit", T] or ["write", page] (the buffer manager writes a page to disk); transactions and
 * pages are numbered from 1. The log has room for logSize records. */
function wal(t: Tracer, values: number[], transactions: number, logSize: number, ops: Op[]): Database {
  const db = new Database(t, values, logSize);
  for (const op of ops) {
    if (op[0] === 'update') {
      db.update(op[1], op[2], op[3]);
    } else if (op[0] === 'commit') {
      db.commit(op[1]);
    } else {
      db.writePage(op[1]);
    }
  }
  db.crash();
  const losers = db.analysis(transactions);
  db.redo();
  db.undo(losers);
  t.note('Recovery is complete: the pages hold every committed change and nothing else');
  return db;
}

export function run(
  input: { values: number[]; transactions: number; log_size: number; ops: Op[] },
  t: Tracer,
): void {
  t.legend('frontier', 'Not on disk');
  t.legend('done', 'Committed');
  t.legend('path', 'Redone');
  t.legend('visited', 'Already on disk');
  t.legend('rejected', 'Rolled back');
  t.legend('target', 'Compensation');
  wal(t, input.values, input.transactions, input.log_size, input.ops);
}
