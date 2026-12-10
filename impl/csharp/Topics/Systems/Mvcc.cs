// Multiversion concurrency control under snapshot isolation: a write never overwrites a value but adds
// a new version, stamped with the commit time from which it is valid; the version it replaces is
// stamped as ending then. A transaction reads the database as of the moment it began, its snapshot, by
// picking for each key the version whose lifetime contains that moment, so readers never wait for
// writers. Of two concurrent transactions that write the same key, the first to commit wins and the
// other aborts. Versions no running transaction can see are garbage, and vacuum frees their slots.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class Mvcc
{
    private const int Key = 0, Value = 1, Begin = 2, End = 3; // the columns of the versions table; an empty end means "still current"
    private const int Snapshot = 0, Commit = 1, Writes = 2; // the columns of the transactions table; Writes + k - 1 holds key k

    public enum Status { Waiting, Active, Committed, Aborted } // what a transaction is doing

    public sealed class Database
    {
        private readonly Tracer _t;
        private readonly int _keys; // keys are numbered from 1
        private readonly TracedGrid _versions;
        private readonly TracedGrid _txns;
        private readonly bool[] _used;
        private readonly int[] _snapshot;
        private readonly bool[][] _writes; // which keys each has written
        private int _clock; // the time of the last commit

        public Status[] Statuses { get; }

        public Database(Tracer t, IReadOnlyList<int> initial, int slots, int transactions)
        {
            _t = t;
            _keys = initial.Count;
            _versions = t.Table("versions", Enumerable.Range(1, slots).Select(s => $"slot {s}").ToList(),
                ["key", "value", "begin", "end"]);
            _txns = t.Table("transactions", Enumerable.Range(1, transactions).Select(n => $"T{n}").ToList(),
                new[] { "snapshot", "commit" }.Concat(Enumerable.Range(1, _keys).Select(k => $"key {k}")).ToList());
            _used = new bool[slots];
            Statuses = new Status[transactions];
            _snapshot = new int[transactions];
            _writes = Enumerable.Range(0, transactions).Select(_ => new bool[_keys]).ToArray();
            t.Set("clock", _clock);
            for (int k = 0; k < _keys; k++) // the initial data was committed at time 0
            {
                AddVersion(k + 1, initial[k], 0);
            }
        }

        /// <summary>Put a new version in the first free slot. It has no end: it is current.</summary>
        private void AddVersion(int key, int value, int begin)
        {
            int slot = Array.IndexOf(_used, false);
            _used[slot] = true;
            _versions.Set(slot, Key, key);
            _versions.Set(slot, Value, value);
            _versions.Set(slot, Begin, begin);
        }

        /// <summary>The snapshot is the time of the last commit: the transaction sees everything committed by then.</summary>
        public void BeginTransaction(int txn)
        {
            Statuses[txn] = Status.Active;
            _snapshot[txn] = _clock;
            _txns.Set(txn, Snapshot, _clock);
            _txns.Mark(txn, Snapshot, "frontier");
        }

        /// <summary>The value of key as of the transaction's snapshot, or of its own write if it has made one.</summary>
        public int Read(int txn, int key)
        {
            string name = $"T{txn + 1}";
            if (_writes[txn][key - 1])
            {
                int own = _txns.Get(txn, Writes + key - 1);
                _t.Note($"{name} reads key {key} = {own}: its own write, which no one else can see yet");
                return own;
            }
            int snap = _snapshot[txn];
            for (int slot = 0; slot < _used.Length; slot++)
            {
                if (!_used[slot] || _versions.Get(slot, Key) != key)
                {
                    continue;
                }
                int begin = _versions.Get(slot, Begin);
                int end = _versions.Get(slot, End); // 0 if empty: no end yet
                if (begin <= snap && (end == 0 || snap < end))
                {
                    int value = _versions.Get(slot, Value);
                    _versions.Mark(slot, Value, "target");
                    string lifetime = end > 0 ? $"[{begin}, {end})" : $"from {begin} on";
                    _t.Note($"{name} reads key {key} = {value}: the version in slot {slot + 1}, valid {lifetime}, " +
                            $"contains its snapshot time {snap}");
                    _versions.Mark(slot, Value, "idle");
                    return value;
                }
            }
            throw new InvalidOperationException("every key has a version visible to every snapshot");
        }

        /// <summary>Keep the write with the transaction until it commits; no one else can see it.</summary>
        public void Write(int txn, int key, int value)
        {
            _writes[txn][key - 1] = true;
            _txns.Set(txn, Writes + key - 1, value);
        }

        /// <summary>The slot of the key's newest committed version, the one with no end.</summary>
        private int Current(int key)
        {
            for (int slot = 0; slot < _used.Length; slot++)
            {
                if (!_used[slot] || _versions.Get(slot, Key) != key)
                {
                    continue;
                }
                if (_versions.Get(slot, End) == 0)
                {
                    return slot;
                }
            }
            throw new InvalidOperationException("every key has a current version");
        }

        /// <summary>First committer wins: if another transaction has committed a newer version of a key this
        /// one wrote since its snapshot, abort. Otherwise end each old version and add the new one, all
        /// stamped with a new commit time. Return whether it committed.</summary>
        public bool CommitTransaction(int txn)
        {
            string name = $"T{txn + 1}";
            int snap = _snapshot[txn];
            for (int k = 0; k < _keys; k++)
            {
                if (!_writes[txn][k])
                {
                    continue;
                }
                int newest = Current(k + 1);
                int begin = _versions.Get(newest, Begin);
                if (begin > snap)
                {
                    _t.Note($"Key {k + 1} has a version committed at {begin}, after {name}'s snapshot at {snap}: " +
                            $"a concurrent transaction wrote it first, so {name} aborts");
                    Finish(txn, Status.Aborted);
                    return false;
                }
            }
            if (_writes[txn].Any(w => w))
            {
                _clock++;
                _t.Set("clock", _clock);
                _txns.Set(txn, Commit, _clock);
                _t.Note($"{name} commits at time {_clock}: each key it wrote gets a new version from {_clock} on, " +
                        $"and the version it replaces ends at {_clock}");
                for (int k = 0; k < _keys; k++)
                {
                    if (_writes[txn][k])
                    {
                        int value = _txns.Get(txn, Writes + k);
                        int old = Current(k + 1);
                        _versions.Set(old, End, _clock);
                        AddVersion(k + 1, value, _clock);
                    }
                }
            }
            Finish(txn, Status.Committed);
            return true;
        }

        private void Finish(int txn, Status status)
        {
            Statuses[txn] = status;
            for (int k = 0; k < _keys; k++)
            {
                if (_writes[txn][k])
                {
                    _txns.Clear(txn, Writes + k);
                }
            }
            _txns.Mark(txn, Snapshot, status == Status.Committed ? "done" : "rejected");
        }

        /// <summary>Free every old version that no running transaction can see. Later transactions see only
        /// current versions, so an ended version is garbage unless a running snapshot falls in its lifetime.
        /// Return the slots freed, numbered from 1.</summary>
        public List<int> Vacuum()
        {
            var running = Enumerable.Range(0, Statuses.Length).Where(n => Statuses[n] == Status.Active).ToList();
            var freed = new List<int>();
            for (int slot = 0; slot < _used.Length; slot++)
            {
                if (!_used[slot])
                {
                    continue;
                }
                int end = _versions.Get(slot, End);
                if (end == 0)
                {
                    continue; // current
                }
                int begin = _versions.Get(slot, Begin);
                if (running.Any(n => begin <= _snapshot[n] && _snapshot[n] < end))
                {
                    continue; // someone may still read it
                }
                foreach (int column in new[] { Key, Value, Begin, End })
                {
                    _versions.Clear(slot, column);
                }
                _used[slot] = false;
                freed.Add(slot + 1);
            }
            string snapshots = string.Join(", ", running.Select(n => _snapshot[n]));
            string plural = running.Count > 1 ? "s" : "";
            string seen = running.Count > 0 ? $"snapshot{plural} {snapshots} in use" : "no transaction running";
            if (freed.Count == 1)
            {
                _t.Note($"Vacuum, with {seen}: slot {freed[0]} held a version no one can see, and is free again");
            }
            else if (freed.Count > 1)
            {
                _t.Note($"Vacuum, with {seen}: slots {string.Join(", ", freed)} held versions no one can see, and are free again");
            }
            else
            {
                _t.Note($"Vacuum, with {seen}: every old version may still be read, so nothing is freed");
            }
            return freed;
        }
    }

    /// <summary>Run the schedule and return the database and the value of every read, in order. A step is
    /// ["begin", T], ["read", T, key], ["write", T, key, value], ["commit", T] or ["vacuum"]; transactions
    /// and keys are numbered from 1.</summary>
    public static (Database Db, List<int> Reads) Execute(Tracer t, IReadOnlyList<int> initial, int slots,
        int transactions, JsonElement schedule)
    {
        var db = new Database(t, initial, slots, transactions);
        var reads = new List<int>();
        foreach (JsonElement step in schedule.EnumerateArray())
        {
            string kind = step[0].GetString()!;
            if (kind == "vacuum")
            {
                db.Vacuum();
                continue;
            }
            int txn = step[1].GetInt32() - 1;
            if (kind == "begin")
            {
                db.BeginTransaction(txn);
            }
            else if (kind == "read")
            {
                reads.Add(db.Read(txn, step[2].GetInt32()));
            }
            else if (kind == "write")
            {
                db.Write(txn, step[2].GetInt32(), step[3].GetInt32());
            }
            else
            {
                db.CommitTransaction(txn);
            }
        }
        return (db, reads);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Running");
        t.Legend("done", "Committed");
        t.Legend("rejected", "Aborted");
        t.Legend("target", "Read");
        var initial = input.GetProperty("initial").EnumerateArray().Select(v => v.GetInt32()).ToList();
        Execute(t, initial, input.GetProperty("slots").GetInt32(), input.GetProperty("transactions").GetInt32(),
            input.GetProperty("schedule"));
    }
}
