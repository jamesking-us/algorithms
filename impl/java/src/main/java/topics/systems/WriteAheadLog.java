// Write-ahead logging with ARIES-style recovery, simplified: every change to a page is first described
// by a log record (its log sequence number, transaction, page, and the value before and after), and the
// log must reach disk before the page does, and before a commit returns. After a crash, recovery reads
// the log on disk three times: analysis finds the transactions that never committed, redo repeats every
// logged change the disk pages lack, and undo rolls back the uncommitted ones, logging each step.
package topics.systems;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class WriteAheadLog {
    private WriteAheadLog() {}

    private static final int TXN = 0, PAGE = 1, BEFORE = 2, AFTER = 3; // the columns of the log
    private static final int VALUE = 0, PAGE_LSN = 1; // the columns of the buffer and the disk
    private static final int LAST_LSN = 0; // the column of the transactions table
    private static final int UPDATE = 0, COMMIT = 1, COMPENSATION = 2; // kinds of log record
    private static final String[] FLUSHED_MARK = {"idle", "done", "target"}; // how a record of each kind is marked once on disk

    private static List<String> numbered(String prefix, int count) {
        List<String> out = new ArrayList<>();
        for (int k = 1; k <= count; k++) {
            out.add(prefix + k);
        }
        return out;
    }

    public static final class Database {
        private final Tracer t;
        private final int pages; // pages are numbered from 1
        private final TracedGrid log;
        private final TracedGrid buffer; // pages in memory
        private final TracedGrid disk;
        private final int[] kind; // by LSN; LSNs start at 1
        private int nextLsn = 1;
        private int flushed = 0; // the log is on disk up to this LSN

        public Database(Tracer t, int[] values, int logSize) {
            this.t = t;
            this.pages = values.length;
            log = t.table("log", numbered("LSN ", 0), List.of("txn", "page", "before", "after")); // grows a row per new LSN
            buffer = t.table("buffer", numbered("page ", pages), List.of("value", "page LSN"));
            disk = t.table("disk", numbered("page ", pages), List.of("value", "page LSN"));
            kind = new int[logSize + 1];
            t.set("flushed to LSN", flushed);
            for (int p = 0; p < pages; p++) {
                disk.set(p, VALUE, values[p]);
                disk.set(p, PAGE_LSN, 0);
                buffer.set(p, VALUE, values[p]);
                buffer.set(p, PAGE_LSN, 0);
            }
        }

        public TracedGrid buffer() {
            return buffer;
        }

        // -- normal processing ----------------------------------------------------------------

        /**
         * Add a record to the log tail in memory and return its LSN. A commit has no page, and a
         * compensation record no before value.
         */
        private int append(int recordKind, int txn, int page, int before, int after) {
            int lsn = nextLsn;
            nextLsn++;
            kind[lsn] = recordKind;
            if (lsn > log.rows()) {
                log.addRow("LSN " + lsn); // a slot freed by a crash is reused
            }
            log.set(lsn - 1, TXN, txn);
            if (recordKind != COMMIT) {
                log.set(lsn - 1, PAGE, page);
                if (recordKind == UPDATE) {
                    log.set(lsn - 1, BEFORE, before);
                }
                log.set(lsn - 1, AFTER, after);
            }
            log.mark(lsn - 1, TXN, "frontier");
            return lsn;
        }

        /** Log the change, then make it in the page in memory, stamped with the record's LSN. */
        public void update(int txn, int page, int value) {
            int before = buffer.get(page - 1, VALUE);
            int lsn = append(UPDATE, txn, page, before, value);
            buffer.set(page - 1, VALUE, value);
            buffer.set(page - 1, PAGE_LSN, lsn);
            buffer.mark(page - 1, VALUE, "frontier"); // dirty: newer than the disk
        }

        /** A transaction has committed once its commit record is on disk. */
        public void commit(int txn) {
            int lsn = append(COMMIT, txn, 0, 0, 0);
            t.note("T" + txn + " commits: its commit record, LSN " + lsn
                    + ", must be on disk before the commit returns, so the log is flushed");
            flush(lsn);
        }

        /** Write the log tail to disk, up to and including LSN upto. */
        private void flush(int upto) {
            for (int lsn = flushed + 1; lsn <= upto; lsn++) {
                log.mark(lsn - 1, TXN, FLUSHED_MARK[kind[lsn]]);
            }
            flushed = upto;
            t.set("flushed to LSN", flushed);
        }

        /**
         * The buffer manager writes a page to disk, perhaps with uncommitted changes in it. The write-ahead
         * rule: first the log, up to the page's LSN.
         */
        public void writePage(int page) {
            int pageLsn = buffer.get(page - 1, PAGE_LSN);
            if (pageLsn > flushed) {
                t.note("Page " + page + " holds the change of LSN " + pageLsn + ", which is not on disk yet: the log goes first");
                flush(pageLsn);
            }
            int value = buffer.get(page - 1, VALUE);
            disk.set(page - 1, VALUE, value);
            disk.set(page - 1, PAGE_LSN, pageLsn);
            buffer.mark(page - 1, VALUE, "idle");
        }

        /** Memory is lost: the buffer and the log tail that was never flushed. */
        public void crash() {
            int lost = nextLsn - 1 - flushed;
            if (lost == 0) {
                t.note("Crash: the pages in memory are lost. Every log record had reached disk");
            } else if (lost == 1) {
                t.note("Crash: the pages in memory are lost, and so is the one log record never flushed");
            } else {
                t.note("Crash: the pages in memory are lost, and so are the " + lost + " log records never flushed");
            }
            for (int lsn = flushed + 1; lsn < nextLsn; lsn++) {
                for (int column : new int[] {TXN, PAGE, BEFORE, AFTER}) {
                    log.clear(lsn - 1, column);
                }
                log.mark(lsn - 1, TXN, "idle");
            }
            nextLsn = flushed + 1; // the log goes on from the end of what is on disk
            for (int p = 0; p < pages; p++) {
                buffer.clear(p, VALUE);
                buffer.clear(p, PAGE_LSN);
                buffer.mark(p, VALUE, "idle");
            }
        }

        // -- recovery -------------------------------------------------------------------------

        /**
         * Scan the log on disk: find each transaction's last record, and whether it committed. Return which
         * transactions are losers, that must be rolled back.
         */
        public boolean[] analysis(int transactions) {
            TracedGrid table = t.table("transactions", numbered("T", transactions), List.of("last LSN"));
            boolean[] seen = new boolean[transactions + 1];
            boolean[] committed = new boolean[transactions + 1];
            for (int lsn = 1; lsn <= flushed; lsn++) {
                int txn = log.get(lsn - 1, TXN);
                seen[txn] = true;
                table.set(txn - 1, LAST_LSN, lsn);
                if (kind[lsn] == COMMIT) {
                    committed[txn] = true;
                    table.mark(txn - 1, LAST_LSN, "done");
                }
            }
            boolean[] losers = new boolean[transactions + 1];
            List<String> names = new ArrayList<>();
            for (int txn = 1; txn <= transactions; txn++) {
                losers[txn] = seen[txn] && !committed[txn];
                if (losers[txn]) {
                    names.add("T" + txn);
                }
            }
            for (int txn = 1; txn <= transactions; txn++) {
                if (losers[txn]) {
                    table.mark(txn - 1, LAST_LSN, "rejected");
                }
            }
            if (names.size() == 1) {
                t.note("Analysis: " + names.get(0) + " never committed, so its changes must be rolled back");
            } else if (!names.isEmpty()) {
                t.note("Analysis: " + String.join(", ", names) + " never committed, so their changes must be rolled back");
            } else {
                t.note("Analysis: every transaction in the log committed, so nothing will be rolled back");
            }
            return losers;
        }

        /**
         * Repeat history: reapply every logged change, by winners and losers alike, unless the page on disk
         * already has it, which its page LSN tells.
         */
        public void redo() {
            for (int p = 0; p < pages; p++) {
                int value = disk.get(p, VALUE);
                int pageLsn = disk.get(p, PAGE_LSN);
                buffer.set(p, VALUE, value);
                buffer.set(p, PAGE_LSN, pageLsn);
            }
            for (int lsn = 1; lsn <= flushed; lsn++) {
                if (kind[lsn] == COMMIT) {
                    continue;
                }
                int page = log.get(lsn - 1, PAGE);
                int pageLsn = buffer.get(page - 1, PAGE_LSN);
                if (pageLsn >= lsn) {
                    log.mark(lsn - 1, TXN, "visited");
                    t.note("Page " + page + " has page LSN " + pageLsn + ": the change of LSN " + lsn
                            + " reached disk before the crash, so redo skips it");
                    continue;
                }
                int after = log.get(lsn - 1, AFTER);
                buffer.set(page - 1, VALUE, after);
                buffer.set(page - 1, PAGE_LSN, lsn);
                buffer.mark(page - 1, VALUE, "frontier");
                log.mark(lsn - 1, TXN, "path");
            }
        }

        /** Roll back the losers' changes, newest first, logging each as a compensation record. */
        public void undo(boolean[] losers) {
            for (int lsn = flushed; lsn > 0; lsn--) {
                if (kind[lsn] != UPDATE) {
                    continue;
                }
                int txn = log.get(lsn - 1, TXN);
                if (!losers[txn]) {
                    continue;
                }
                int page = log.get(lsn - 1, PAGE);
                int before = log.get(lsn - 1, BEFORE);
                int clr = append(COMPENSATION, txn, page, 0, before);
                buffer.set(page - 1, VALUE, before);
                buffer.set(page - 1, PAGE_LSN, clr);
                buffer.mark(page - 1, VALUE, "frontier");
                log.mark(lsn - 1, TXN, "rejected");
                t.note("Undo LSN " + lsn + ": page " + page + " gets back " + before + ", and LSN " + clr
                        + " records that, so a crash during recovery never undoes it twice");
            }
            if (nextLsn - 1 > flushed) {
                flush(nextLsn - 1);
            }
        }
    }

    /**
     * Run the operations, crash, recover, and return the database. An operation is ["update", T, page,
     * value], ["commit", T] or ["write", page] (the buffer manager writes a page to disk); transactions and
     * pages are numbered from 1. The log has room for logSize records.
     */
    public static Database wal(Tracer t, int[] values, int transactions, int logSize, List<Json> ops) {
        Database db = new Database(t, values, logSize);
        for (Json op : ops) {
            String kind = op.get(0).asString();
            if (kind.equals("update")) {
                db.update(op.get(1).asInt(), op.get(2).asInt(), op.get(3).asInt());
            } else if (kind.equals("commit")) {
                db.commit(op.get(1).asInt());
            } else {
                db.writePage(op.get(1).asInt());
            }
        }
        db.crash();
        boolean[] losers = db.analysis(transactions);
        db.redo();
        db.undo(losers);
        t.note("Recovery is complete: the pages hold every committed change and nothing else");
        return db;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Not on disk");
        t.legend("done", "Committed");
        t.legend("path", "Redone");
        t.legend("visited", "Already on disk");
        t.legend("rejected", "Rolled back");
        t.legend("target", "Compensation");
        wal(t, input.get("values").asIntArray(), input.get("transactions").asInt(), input.get("log_size").asInt(),
                input.get("ops").asList());
    }
}
