// Idempotency keys: a client that gets no reply cannot tell whether its request was lost or only the
// answer, so it sends the request again. A server that keeps a table of keys looks the key up first: a
// key it has seen is answered from the stored result, and the side effect is not repeated. A key that is
// still being worked on makes the duplicate wait, a key reused with other arguments is refused, and a key
// that has expired is a new request again. The client and its lost replies are a script.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class IdempotencyKeys
{
    private const int Time = 0, Key = 1, ServerDid = 2, Reply = 3; // the columns of the client's attempts
    private const int Amount = 0, Receipt = 1, Expires = 2; // the columns of the server's key table
    private const int Paid = 0, At = 1, Number = 2; // the columns of the ledger

    /// <summary>A payment service: every charge it performs is a row of the ledger. A charge takes
    /// `work`; a key is remembered for `ttl` after its charge is finished.</summary>
    public sealed class Server(TracedGrid keys, TracedGrid ledger, Tracer t, int work, int ttl)
    {
        private readonly List<string> _names = []; // one entry per row of the key table
        private readonly List<int> _amounts = [];
        private readonly List<int> _receipts = [];
        private readonly List<int> _finished = []; // when the charge is done and its result stored
        private readonly List<bool> _live = []; // false once the key has expired
        private int _charged;

        public List<int> Charges { get; } = []; // the operation behind each row of the ledger

        /// <summary>The row of a key that is still remembered, or -1. Keys past their time are forgotten
        /// first.</summary>
        private int Find(string key, int now)
        {
            int found = -1;
            for (int row = 0; row < _names.Count; row++)
            {
                if (!_live[row])
                {
                    continue;
                }
                if (_finished[row] + ttl <= now)
                {
                    _live[row] = false;
                    keys.SetText(row, Expires, "gone");
                }
                else if (_names[row] == key)
                {
                    found = row;
                }
            }
            return found;
        }

        /// <summary>The side effect: take the money and write it in the ledger. Return the receipt
        /// number.</summary>
        private int Charge(int now, int op, int amount)
        {
            int receipt = 101 + Charges.Count;
            int row = ledger.AddRow($"op {op}");
            ledger.Set(row, Paid, amount);
            ledger.Set(row, At, now);
            ledger.Set(row, Number, receipt);
            bool repeated = Charges.Contains(op);
            Charges.Add(op);
            _charged += amount;
            t.Set("charged in total", _charged);
            if (repeated)
            {
                for (int column = 0; column <= Number; column++)
                {
                    ledger.Mark(row, column, "rejected");
                }
                t.Note($"Operation {op} has been charged a second time: the server could not know this request "
                    + "was a retry");
            }
            return receipt;
        }

        /// <summary>Serve one request. Return what the server did ("act", "same", "wait" or "clash"), the
        /// receipt (0 if refused) and the time of the reply.</summary>
        public (string Did, int Receipt, int ReplyTime) Handle(int now, int op, string key, int amount)
        {
            if (key == "") // no key: every request is new
            {
                return ("act", Charge(now, op, amount), now + work);
            }
            int row = Find(key, now);
            if (row < 0)
            {
                int receipt = Charge(now, op, amount);
                row = keys.AddRow(key);
                _names.Add(key);
                _amounts.Add(amount);
                _receipts.Add(receipt);
                _finished.Add(now + work);
                _live.Add(true);
                keys.Set(row, Amount, amount);
                keys.Set(row, Receipt, receipt);
                keys.Set(row, Expires, now + work + ttl);
                return ("act", receipt, now + work);
            }
            keys.Get(row, Amount);
            if (_amounts[row] != amount) // the same key for a different request: a client bug
            {
                t.Note($"Key {key} was first used to pay {_amounts[row]}, not {amount}: the server refuses a key "
                    + "reused for a different request");
                return ("clash", 0, now);
            }
            keys.Get(row, Receipt);
            if (now < _finished[row]) // the first request is still running
            {
                t.Note($"Key {key} is still being worked on: the duplicate waits until time {_finished[row]} "
                    + "and gets the first request's result");
                return ("wait", _receipts[row], _finished[row]);
            }
            return ("same", _receipts[row], now);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Charged");
        t.Legend("visited", "Answered from the key table");
        t.Legend("frontier", "Reply lost");
        t.Legend("target", "Refused");
        t.Legend("rejected", "Charged twice");
        TracedGrid attempts = t.Table("attempts", [], ["time", "key", "server", "reply"]);
        TracedGrid keys = t.Table("key table", [], ["amount", "receipt", "expires"]);
        TracedGrid ledger = t.Table("ledger", [], ["amount", "time", "receipt"]);
        var server = new Server(keys, ledger, t, input.GetProperty("work").GetInt32(), input.GetProperty("ttl").GetInt32());
        t.Set("charged in total", 0);
        foreach (JsonElement attempt in input.GetProperty("attempts").EnumerateArray())
        {
            int now = attempt.GetProperty("time").GetInt32();
            int op = attempt.GetProperty("op").GetInt32();
            int amount = attempt.GetProperty("amount").GetInt32();
            string key = attempt.GetProperty("key").GetString()!;
            t.Set("time", now);
            int row = attempts.AddRow($"op {op}: pay {amount}");
            attempts.Set(row, Time, now);
            attempts.SetText(row, Key, key != "" ? key : "-");
            var (did, receipt, _) = server.Handle(now, op, key, amount);
            attempts.SetText(row, ServerDid, did);
            attempts.Mark(row, ServerDid, did == "act" ? "done" : did == "clash" ? "target" : "visited");
            if (did == "clash")
            {
                attempts.SetText(row, Reply, "err");
                attempts.Mark(row, Reply, "target");
            }
            else if (attempt.GetProperty("lost").GetBoolean())
            {
                attempts.SetText(row, Reply, "lost");
                attempts.Mark(row, Reply, "frontier");
            }
            else
            {
                attempts.Set(row, Reply, receipt);
            }
        }
        var ops = new List<int>();
        var twice = new List<int>();
        foreach (int op in server.Charges)
        {
            if (!ops.Contains(op))
            {
                ops.Add(op);
            }
            else if (!twice.Contains(op))
            {
                twice.Add(op);
            }
        }
        string summary = $"{server.Charges.Count} charges for {ops.Count} {(ops.Count == 1 ? "operation" : "operations")}";
        if (twice.Count > 0)
        {
            t.Note($"{summary}: {string.Join(", ", twice.Select(op => $"op {op}"))} paid more than once");
        }
        else
        {
            t.Note($"{summary}: every operation was paid exactly once");
        }
    }
}
