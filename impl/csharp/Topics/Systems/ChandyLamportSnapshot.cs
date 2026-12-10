// Chandy-Lamport snapshot: record a consistent global state of processes that keep passing messages
// over FIFO channels, without stopping them. The initiator records its own state and sends a marker on
// every outgoing channel. A process that receives its first marker records its state, sends markers on
// all its outgoing channels, and starts recording what arrives on its other incoming channels; each
// channel's recording stops when the marker comes down it. What a channel recorded is what was in
// flight across the cut.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class ChandyLamportSnapshot
{
    private const int Marker = -1; // a message is a number of tokens, or the marker
    private const int Recorded = 0; // the column of the snapshot table

    public sealed class Snapshot
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly int _n;
        private readonly int[] _tokens;
        private readonly List<(int U, int V)> _channels; // channel c runs from process U to process V
        private readonly List<Queue<int>> _queue; // oldest message first
        private readonly bool[] _stateRecorded;
        private readonly bool[] _recording;

        public TracedGrid Table { get; }

        public Snapshot(TracedGraph g, Tracer t, IReadOnlyList<int> tokens)
        {
            _g = g;
            _t = t;
            _n = g.Size;
            _tokens = tokens.ToArray();
            _channels = g.Edges.Select(e => (e.U, e.V)).ToList();
            _queue = _channels.Select(_ => new Queue<int>()).ToList();
            _stateRecorded = new bool[_n];
            _recording = new bool[_channels.Count];
            var rows = Enumerable.Range(0, _n).Select(g.Label)
                .Concat(_channels.Select(c => $"{g.Label(c.U)} to {g.Label(c.V)}")).ToList();
            Table = t.Table("snapshot", rows, ["recorded"]);
            for (int p = 0; p < _n; p++)
            {
                g.SetValue(p, _tokens[p]);
            }
            t.Set("tokens", _tokens.Sum());
        }

        public bool StateRecorded(int p) => _stateRecorded[p];

        public int Tokens(int p) => _tokens[p];

        public int Channel(int u, int v) => _channels.IndexOf((u, v));

        /// <summary>Label a channel with what is in it, the next message to arrive first; M is a marker.</summary>
        private void Show(int c)
        {
            var (u, v) = _channels[c];
            _g.LabelEdge(u, v, _queue[c].Count == 0
                ? null
                : string.Join(" ", _queue[c].Select(m => m == Marker ? "M" : m.ToString())));
        }

        private void Send(int u, int v, int message)
        {
            int c = Channel(u, v);
            _queue[c].Enqueue(message);
            Show(c);
        }

        /// <summary>Process p sends some of its tokens to q.</summary>
        public void Transfer(int p, int q, int amount)
        {
            _tokens[p] -= amount;
            _g.SetValue(p, _tokens[p]);
            Send(p, q, amount);
        }

        /// <summary>Process p records its own state, sends a marker on every outgoing channel and starts
        /// recording every incoming channel except via, the one its first marker came down (-1 for the
        /// initiator).</summary>
        public void RecordState(int p, int via)
        {
            _stateRecorded[p] = true;
            Table.Set(p, Recorded, _tokens[p]);
            _g.MarkNode(p, "done");
            foreach (var (u, v) in _channels)
            {
                if (u == p)
                {
                    Send(p, v, Marker);
                }
            }
            for (int c = 0; c < _channels.Count; c++)
            {
                if (_channels[c].V == p && c != via)
                {
                    _recording[c] = true;
                    Table.Set(_n + c, Recorded, 0);
                    _g.MarkEdge(_channels[c].U, _channels[c].V, "frontier");
                }
            }
        }

        /// <summary>The oldest message on channel c arrives.</summary>
        public void Receive(int c)
        {
            var (u, v) = _channels[c];
            int message = _queue[c].Dequeue();
            _g.Inspect(u, v);
            Show(c);
            if (message == Marker)
            {
                if (!_stateRecorded[v])
                {
                    _t.Note($"{_g.Label(v)} gets its first marker, from {_g.Label(u)}: it records its {_tokens[v]} tokens, " +
                            $"and the channel from {_g.Label(u)} as empty");
                    Table.Set(_n + c, Recorded, 0);
                    FinishChannel(c);
                    RecordState(v, c);
                }
                else
                {
                    _recording[c] = false;
                    FinishChannel(c);
                }
                return;
            }
            _tokens[v] += message;
            _g.SetValue(v, _tokens[v]);
            if (_recording[c]) // sent before u recorded its state, received after v recorded its own
            {
                int recorded = Table.Get(_n + c, Recorded);
                Table.Set(_n + c, Recorded, recorded + message);
                _t.Note($"This message of {message} was in flight across the cut: it goes into the record of the " +
                        $"channel from {_g.Label(u)} to {_g.Label(v)}");
            }
        }

        private void FinishChannel(int c)
        {
            _g.MarkEdge(_channels[c].U, _channels[c].V, "done");
            Table.Mark(_n + c, Recorded, "done");
        }

        /// <summary>Deliver everything still in the channels, a message from each in turn, so every marker
        /// arrives.</summary>
        public void Drain()
        {
            while (_queue.Any(q => q.Count > 0))
            {
                for (int c = 0; c < _channels.Count; c++)
                {
                    if (_queue[c].Count > 0)
                    {
                        Receive(c);
                    }
                }
            }
        }
    }

    /// <summary>Play the events, then drain the channels, and return the snapshot. An event is
    /// ["send", p, q, k] (p sends k tokens to q), ["receive", p, q] (the oldest message from p to q
    /// arrives) or ["snapshot", p] (p starts a snapshot).</summary>
    public static Snapshot Record(TracedGraph g, Tracer t, IReadOnlyList<int> tokens, JsonElement events)
    {
        var s = new Snapshot(g, t, tokens);
        foreach (JsonElement e in events.EnumerateArray())
        {
            string kind = e[0].GetString()!;
            int p = e[1].GetInt32();
            if (kind == "send")
            {
                s.Transfer(p, e[2].GetInt32(), e[3].GetInt32());
            }
            else if (kind == "receive")
            {
                s.Receive(s.Channel(p, e[2].GetInt32()));
            }
            else if (!s.StateRecorded(p))
            {
                t.Note($"{g.Label(p)} starts a snapshot: it records its {s.Tokens(p)} tokens and sends a marker on " +
                       "each of its outgoing channels");
                s.RecordState(p, -1);
            }
        }
        s.Drain();
        int total = 0;
        for (int row = 0; row < s.Table.Rows; row++)
        {
            total += s.Table.Get(row, Recorded);
        }
        t.Set("tokens in snapshot", total);
        t.Note($"The snapshot holds {total} tokens, as many as the system has always had: no token is counted " +
               "twice and none is missed");
        return s;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Recording");
        t.Legend("done", "Recorded");
        TracedGraph g = t.Graph("processes", input.GetProperty("graph"));
        var tokens = input.GetProperty("tokens").EnumerateArray().Select(k => k.GetInt32()).ToList();
        Record(g, t, tokens, input.GetProperty("events"));
    }
}
