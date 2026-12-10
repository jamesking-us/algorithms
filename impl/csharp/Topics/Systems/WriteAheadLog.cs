// Write-ahead logging with ARIES-style recovery, simplified: every change to a page is first described
// by a log record (its log sequence number, transaction, page, and the value before and after), and the
// log must reach disk before the page does, and before a commit returns. After a crash, recovery reads
// the log on disk three times: analysis finds the transactions that never committed, redo repeats every
// logged change the disk pages lack, and undo rolls back the uncommitted ones, logging each step.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class WriteAheadLog
{
    private const int Txn = 0, Page = 1, Before = 2, After = 3; // the columns of the log
    private const int Value = 0, PageLsn = 1; // the columns of the buffer and the disk
    private const int LastLsn = 0; // the column of the transactions table

    private enum Kind { Update, Commit, Compensation } // kinds of log record

    private static readonly string[] FlushedMark = ["idle", "done", "target"]; // how a record of each kind is marked once on disk

    private static List<string> Numbered(string prefix, int count) =>
        Enumerable.Range(1, count).Select(k => $"{prefix}{k}").ToList();

    public sealed class Database
    {
        private readonly Tracer _t;
        private readonly int _pages; // pages are numbered from 1
        private readonly TracedGrid _log;
        private readonly TracedGrid _disk;
        private readonly Kind[] _kind; // by LSN; LSNs start at 1
        private int _nextLsn = 1;
        private int _flushed; // the log is on disk up to this LSN

        public TracedGrid Buffer { get; } // pages in memory

        public Database(Tracer t, IReadOnlyList<int> values, int logSize)
        {
            _t = t;
            _pages = values.Count;
            _log = t.Table("log", Numbered("LSN ", 0), ["txn", "page", "before", "after"]); // grows a row per new LSN
            Buffer = t.Table("buffer", Numbered("page ", _pages), ["value", "page LSN"]);
            _disk = t.Table("disk", Numbered("page ", _pages), ["value", "page LSN"]);
            _kind = new Kind[logSize + 1];
            t.Set("flushed to LSN", _flushed);
            for (int p = 0; p < _pages; p++)
            {
                _disk.Set(p, Value, values[p]);
                _disk.Set(p, PageLsn, 0);
                Buffer.Set(p, Value, values[p]);
                Buffer.Set(p, PageLsn, 0);
            }
        }

        // -- normal processing --------------------------------------------------------------------

        /// <summary>Add a record to the log tail in memory and return its LSN. A commit has no page, and a
        /// compensation record no before value.</summary>
        private int Append(Kind kind, int txn, int page, int before, int after)
        {
            int lsn = _nextLsn;
            _nextLsn++;
            _kind[lsn] = kind;
            if (lsn > _log.Rows)
            {
                _log.AddRow($"LSN {lsn}"); // a slot freed by a crash is reused
            }
            _log.Set(lsn - 1, Txn, txn);
            if (kind != Kind.Commit)
            {
                _log.Set(lsn - 1, Page, page);
                if (kind == Kind.Update)
                {
                    _log.Set(lsn - 1, Before, before);
                }
                _log.Set(lsn - 1, After, after);
            }
            _log.Mark(lsn - 1, Txn, "frontier");
            return lsn;
        }

        /// <summary>Log the change, then make it in the page in memory, stamped with the record's LSN.</summary>
        public void Update(int txn, int page, int value)
        {
            int before = Buffer.Get(page - 1, Value);
            int lsn = Append(Kind.Update, txn, page, before, value);
            Buffer.Set(page - 1, Value, value);
            Buffer.Set(page - 1, PageLsn, lsn);
            Buffer.Mark(page - 1, Value, "frontier"); // dirty: newer than the disk
        }

        /// <summary>A transaction has committed once its commit record is on disk.</summary>
        public void Commit(int txn)
        {
            int lsn = Append(Kind.Commit, txn, 0, 0, 0);
            _t.Note($"T{txn} commits: its commit record, LSN {lsn}, must be on disk before the commit returns, so the log is flushed");
            Flush(lsn);
        }

        /// <summary>Write the log tail to disk, up to and including LSN upto.</summary>
        private void Flush(int upto)
        {
            for (int lsn = _flushed + 1; lsn <= upto; lsn++)
            {
                _log.Mark(lsn - 1, Txn, FlushedMark[(int)_kind[lsn]]);
            }
            _flushed = upto;
            _t.Set("flushed to LSN", _flushed);
        }

        /// <summary>The buffer manager writes a page to disk, perhaps with uncommitted changes in it. The
        /// write-ahead rule: first the log, up to the page's LSN.</summary>
        public void WritePage(int page)
        {
            int pageLsn = Buffer.Get(page - 1, PageLsn);
            if (pageLsn > _flushed)
            {
                _t.Note($"Page {page} holds the change of LSN {pageLsn}, which is not on disk yet: the log goes first");
                Flush(pageLsn);
            }
            int value = Buffer.Get(page - 1, Value);
            _disk.Set(page - 1, Value, value);
            _disk.Set(page - 1, PageLsn, pageLsn);
            Buffer.Mark(page - 1, Value, "idle");
        }

        /// <summary>Memory is lost: the buffer and the log tail that was never flushed.</summary>
        public void Crash()
        {
            int lost = _nextLsn - 1 - _flushed;
            if (lost == 0)
            {
                _t.Note("Crash: the pages in memory are lost. Every log record had reached disk");
            }
            else if (lost == 1)
            {
                _t.Note("Crash: the pages in memory are lost, and so is the one log record never flushed");
            }
            else
            {
                _t.Note($"Crash: the pages in memory are lost, and so are the {lost} log records never flushed");
            }
            for (int lsn = _flushed + 1; lsn < _nextLsn; lsn++)
            {
                foreach (int column in new[] { Txn, Page, Before, After })
                {
                    _log.Clear(lsn - 1, column);
                }
                _log.Mark(lsn - 1, Txn, "idle");
            }
            _nextLsn = _flushed + 1; // the log goes on from the end of what is on disk
            for (int p = 0; p < _pages; p++)
            {
                Buffer.Clear(p, Value);
                Buffer.Clear(p, PageLsn);
                Buffer.Mark(p, Value, "idle");
            }
        }

        // -- recovery -----------------------------------------------------------------------------

        /// <summary>Scan the log on disk: find each transaction's last record, and whether it committed.
        /// Return which transactions are losers, that must be rolled back.</summary>
        public bool[] Analysis(int transactions)
        {
            TracedGrid table = _t.Table("transactions", Numbered("T", transactions), ["last LSN"]);
            var seen = new bool[transactions + 1];
            var committed = new bool[transactions + 1];
            for (int lsn = 1; lsn <= _flushed; lsn++)
            {
                int txn = _log.Get(lsn - 1, Txn);
                seen[txn] = true;
                table.Set(txn - 1, LastLsn, lsn);
                if (_kind[lsn] == Kind.Commit)
                {
                    committed[txn] = true;
                    table.Mark(txn - 1, LastLsn, "done");
                }
            }
            var losers = Enumerable.Range(0, transactions + 1).Select(txn => seen[txn] && !committed[txn]).ToArray();
            var names = Enumerable.Range(1, transactions).Where(txn => losers[txn]).Select(txn => $"T{txn}").ToList();
            for (int txn = 1; txn <= transactions; txn++)
            {
                if (losers[txn])
                {
                    table.Mark(txn - 1, LastLsn, "rejected");
                }
            }
            if (names.Count == 1)
            {
                _t.Note($"Analysis: {names[0]} never committed, so its changes must be rolled back");
            }
            else if (names.Count > 1)
            {
                _t.Note($"Analysis: {string.Join(", ", names)} never committed, so their changes must be rolled back");
            }
            else
            {
                _t.Note("Analysis: every transaction in the log committed, so nothing will be rolled back");
            }
            return losers;
        }

        /// <summary>Repeat history: reapply every logged change, by winners and losers alike, unless the
        /// page on disk already has it, which its page LSN tells.</summary>
        public void Redo()
        {
            for (int p = 0; p < _pages; p++)
            {
                int value = _disk.Get(p, Value);
                int pageLsn = _disk.Get(p, PageLsn);
                Buffer.Set(p, Value, value);
                Buffer.Set(p, PageLsn, pageLsn);
            }
            for (int lsn = 1; lsn <= _flushed; lsn++)
            {
                if (_kind[lsn] == Kind.Commit)
                {
                    continue;
                }
                int page = _log.Get(lsn - 1, Page);
                int pageLsn = Buffer.Get(page - 1, PageLsn);
                if (pageLsn >= lsn)
                {
                    _log.Mark(lsn - 1, Txn, "visited");
                    _t.Note($"Page {page} has page LSN {pageLsn}: the change of LSN {lsn} reached disk before the crash, so redo skips it");
                    continue;
                }
                int after = _log.Get(lsn - 1, After);
                Buffer.Set(page - 1, Value, after);
                Buffer.Set(page - 1, PageLsn, lsn);
                Buffer.Mark(page - 1, Value, "frontier");
                _log.Mark(lsn - 1, Txn, "path");
            }
        }

        /// <summary>Roll back the losers' changes, newest first, logging each as a compensation record.</summary>
        public void Undo(bool[] losers)
        {
            for (int lsn = _flushed; lsn > 0; lsn--)
            {
                if (_kind[lsn] != Kind.Update)
                {
                    continue;
                }
                int txn = _log.Get(lsn - 1, Txn);
                if (!losers[txn])
                {
                    continue;
                }
                int page = _log.Get(lsn - 1, Page);
                int before = _log.Get(lsn - 1, Before);
                int clr = Append(Kind.Compensation, txn, page, 0, before);
                Buffer.Set(page - 1, Value, before);
                Buffer.Set(page - 1, PageLsn, clr);
                Buffer.Mark(page - 1, Value, "frontier");
                _log.Mark(lsn - 1, Txn, "rejected");
                _t.Note($"Undo LSN {lsn}: page {page} gets back {before}, and LSN {clr} records that, so a crash during recovery never undoes it twice");
            }
            if (_nextLsn - 1 > _flushed)
            {
                Flush(_nextLsn - 1);
            }
        }
    }

    /// <summary>Run the operations, crash, recover, and return the database. An operation is ["update", T,
    /// page, value], ["commit", T] or ["write", page] (the buffer manager writes a page to disk); transactions
    /// and pages are numbered from 1. The log has room for logSize records.</summary>
    public static Database Recover(Tracer t, IReadOnlyList<int> values, int transactions, int logSize, JsonElement ops)
    {
        var db = new Database(t, values, logSize);
        foreach (JsonElement op in ops.EnumerateArray())
        {
            string kind = op[0].GetString()!;
            if (kind == "update")
            {
                db.Update(op[1].GetInt32(), op[2].GetInt32(), op[3].GetInt32());
            }
            else if (kind == "commit")
            {
                db.Commit(op[1].GetInt32());
            }
            else
            {
                db.WritePage(op[1].GetInt32());
            }
        }
        db.Crash();
        bool[] losers = db.Analysis(transactions);
        db.Redo();
        db.Undo(losers);
        t.Note("Recovery is complete: the pages hold every committed change and nothing else");
        return db;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Not on disk");
        t.Legend("done", "Committed");
        t.Legend("path", "Redone");
        t.Legend("visited", "Already on disk");
        t.Legend("rejected", "Rolled back");
        t.Legend("target", "Compensation");
        var values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToList();
        Recover(t, values, input.GetProperty("transactions").GetInt32(), input.GetProperty("log_size").GetInt32(),
            input.GetProperty("ops"));
    }
}
