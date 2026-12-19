// Quorum replication: a key is kept on N replicas, a write is acknowledged once W of them have
// stored it, and a read answers once R of them have replied. Versions are numbered by the one client
// that writes, so the reader keeps the highest version it hears. When R + W > N every read quorum
// shares a replica with every write quorum, so a read sees the latest acknowledged write. After
// answering, the reader writes the newest copy back to any replica that replied with an older one (read
// repair). While a replica is down, the next node on the ring takes its copy with a hint saying whose it
// is, and hands it back when the replica returns (a sloppy quorum with hinted handoff).
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class QuorumReplication
{
    private const int Version = 0, Value = 1, Hint = 2; // the columns of the replicas table

    /// <summary>An operation: "write", "read", "down" or "up". Replies are the nodes that answer, in order.</summary>
    public sealed record Op(string Kind, int Value, List<int> Replies, int Node);

    /// <summary>The replica a target stands in for, or -1 if it is on the preference list itself.</summary>
    private static int OwnerOf(List<(int Node, int Owner)> targets, int node)
    {
        foreach (var target in targets)
        {
            if (target.Node == node)
            {
                return target.Owner;
            }
        }
        return -1;
    }

    public sealed class Cluster
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly int _replicas; // nodes 0 .. replicas - 1 form the ring; the last node is the client
        private readonly int _client;
        private readonly int _n, _r, _w;
        private readonly int[] _version; // 0: the node holds no copy of the key
        private readonly int[] _value;
        private readonly int[] _hint; // the replica a stand-in holds its copy for, or -1
        private readonly bool[] _down;
        private readonly string[] _shown; // the mark each node shows
        private List<int> _labelled = []; // replicas whose link to the client carries a label
        private int _writes; // the client numbers its writes: version 1 is the initial value
        private int _acknowledged; // the version of the latest write that reached W replicas
        private readonly TracedGrid _table;

        public Cluster(TracedGraph g, Tracer t, int n, int r, int w, int initial)
        {
            _g = g;
            _t = t;
            _replicas = g.Size - 1;
            _client = _replicas;
            _n = n;
            _r = r;
            _w = w;
            _version = new int[_replicas];
            _value = new int[_replicas];
            _hint = Enumerable.Repeat(-1, _replicas).ToArray();
            _down = new bool[_replicas];
            _shown = Enumerable.Repeat("idle", _replicas).ToArray();
            _table = t.Table("replicas", Enumerable.Range(0, _replicas).Select(g.Label).ToList(),
                ["version", "value", "hint for"]);
            t.Set("N", n);
            t.Set("R", r);
            t.Set("W", w);
            for (int i = 0; i < n; i++) // the key's preference list: the first N nodes on the ring
            {
                Store(i, 1, initial);
            }
            _acknowledged = 1;
            Paint();
        }

        private void Store(int node, int version, int value)
        {
            _version[node] = version;
            _value[node] = value;
            _table.Set(node, Version, version);
            _table.Set(node, Value, value);
        }

        /// <summary>Store a version on a node unless it has a newer one; a stand-in also records whose copy it is.</summary>
        private void Put(int node, int owner, int version, int value)
        {
            if (version > _version[node])
            {
                Store(node, version, value);
            }
            if (owner >= 0 && _hint[node] != owner)
            {
                _hint[node] = owner;
                _table.SetText(node, Hint, _g.Label(owner));
            }
        }

        /// <summary>Mark every node: down, holding a hinted copy, up to date, stale, or holding nothing.</summary>
        private void Paint()
        {
            int newest = _version.Max();
            for (int i = 0; i < _replicas; i++)
            {
                string state;
                if (_down[i])
                {
                    state = "pivot";
                }
                else if (_hint[i] >= 0)
                {
                    state = "frontier";
                }
                else if (_version[i] == 0)
                {
                    state = "idle";
                }
                else if (_version[i] == newest)
                {
                    state = "done";
                }
                else
                {
                    state = "rejected";
                }
                if (state != _shown[i])
                {
                    _g.MarkNode(i, state);
                    _shown[i] = state;
                }
            }
        }

        private void Send(int node, string text)
        {
            _g.LabelEdge(_client, node, text);
            if (!_labelled.Contains(node))
            {
                _labelled.Add(node);
            }
        }

        private void ClearLinks()
        {
            foreach (int node in _labelled)
            {
                _g.LabelEdge(_client, node, null);
            }
            _labelled = [];
        }

        /// <summary>The first N nodes that are up, walking the ring from the key's home. A node beyond the
        /// preference list stands in for the first replica of the list that is down.</summary>
        private List<(int Node, int Owner)> Targets()
        {
            var missing = new Queue<int>(Enumerable.Range(0, _n).Where(i => _down[i]));
            var chosen = new List<(int Node, int Owner)>();
            for (int i = 0; i < _replicas; i++)
            {
                if (chosen.Count == _n)
                {
                    break;
                }
                if (_down[i])
                {
                    continue;
                }
                chosen.Add(i < _n ? (i, -1) : (i, missing.Dequeue()));
            }
            return chosen;
        }

        /// <summary>Send the new version to every target; the ones in `replies` store it and acknowledge, in
        /// that order. Return whether W acknowledgements came back.</summary>
        public bool Write(int value, List<int> replies)
        {
            ClearLinks();
            _writes++;
            int version = _writes + 1;
            _t.Set("operation", $"write {value} as version {version}");
            var targets = Targets();
            foreach (var (node, owner) in targets)
            {
                Send(node, $"put #{version}");
                if (owner >= 0)
                {
                    _t.Note($"{_g.Label(owner)} is down: {_g.Label(node)} takes its copy, with a hint that it belongs to {_g.Label(owner)}");
                }
            }
            int acks = 0;
            foreach (int node in replies)
            {
                int owner = OwnerOf(targets, node);
                _g.Inspect(_client, node);
                Put(node, owner, version, value);
                Send(node, "ack");
                acks++;
                if (acks == _w)
                {
                    _acknowledged = version;
                    _t.Set("acknowledged", version);
                    _t.Note($"W = {_w} acknowledged: the client is told the write succeeded");
                }
            }
            Paint();
            List<string> lost = targets.Where(target => !replies.Contains(target.Node)).Select(target => _g.Label(target.Node)).ToList();
            if (lost.Count == 1)
            {
                _t.Note($"The put to {lost[0]} is lost: it keeps the older version");
            }
            else if (lost.Count > 1)
            {
                _t.Note($"The puts to {string.Join(", ", lost)} are lost: they keep the older version");
            }
            if (acks == 0)
            {
                _t.Note($"No acknowledgements of W = {_w}: the write failed");
            }
            else if (acks < _w)
            {
                string kept = string.Join(", ", replies.Select(_g.Label));
                _t.Note($"Only {acks} of W = {_w} acknowledged: the client is told the write failed, yet version {version} stays on {kept} and nothing removes it");
            }
            return acks >= _w;
        }

        /// <summary>Ask every target; answer with the newest of the first R replies, then repair every
        /// replica that replied with an older version. Return the value read, or -1 if fewer than R replied.</summary>
        public int Read(List<int> replies)
        {
            ClearLinks();
            _t.Set("operation", "read");
            var targets = Targets();
            foreach (var (node, _) in targets)
            {
                Send(node, "get");
            }
            int answer = -1;
            int best = -1;
            for (int k = 0; k < replies.Count; k++)
            {
                int node = replies[k];
                _g.Inspect(node, _client);
                int version = _table.Get(node, Version);
                int value = _table.Get(node, Value);
                Send(node, version > 0 ? $"#{version} = {value}" : "no copy");
                if (k < _r && version > best)
                {
                    best = version;
                    answer = value;
                }
                if (k == _r - 1)
                {
                    _t.Set("read", answer);
                    if (best < _acknowledged)
                    {
                        _t.Note($"Replies from R = {_r}: the newest is version {best}, so the read returns {answer}, a stale value, though version {_acknowledged} was acknowledged");
                    }
                    else
                    {
                        _t.Note($"Replies from R = {_r}: the newest is version {best}, so the read returns {answer}");
                    }
                }
            }
            if (replies.Count < _r)
            {
                _t.Note($"Only {replies.Count} of R = {_r} replied: the read fails");
                return -1;
            }
            int newest = replies.Max(node => _version[node]);
            int source = replies.First(node => _version[node] == newest);
            foreach (int node in replies)
            {
                if (_version[node] < newest)
                {
                    int owner = OwnerOf(targets, node);
                    Put(node, owner, newest, _value[source]);
                    Send(node, $"repair #{newest}");
                    _t.Note($"Read repair: {_g.Label(node)} answered with an older version, so it is sent version {newest}");
                }
            }
            Paint();
            return answer;
        }

        public void Fail(int node)
        {
            ClearLinks();
            _down[node] = true;
            _t.Set("operation", $"{_g.Label(node)} goes down");
            Paint();
        }

        /// <summary>The node comes back; every stand-in holding a copy for it hands the copy over and drops it.</summary>
        public void Recover(int node)
        {
            ClearLinks();
            _down[node] = false;
            _t.Set("operation", $"{_g.Label(node)} comes back");
            for (int holder = 0; holder < _replicas; holder++)
            {
                if (_hint[holder] != node)
                {
                    continue;
                }
                bool linked = _g.Edges.Any(e => (e.U == holder && e.V == node) || (e.U == node && e.V == holder));
                if (!linked)
                {
                    _g.AddEdge(holder, node);
                }
                _g.LabelEdge(holder, node, $"handoff #{_version[holder]}");
                if (_version[holder] > _version[node])
                {
                    Store(node, _version[holder], _value[holder]);
                }
                _t.Note($"Hinted handoff: {_g.Label(holder)} gives {_g.Label(node)} the copy it kept for it, then deletes its own");
                _hint[holder] = -1;
                _version[holder] = 0;
                _value[holder] = 0;
                _table.Clear(holder, Version);
                _table.Clear(holder, Value);
                _table.Clear(holder, Hint);
                if (linked)
                {
                    _g.LabelEdge(holder, node, null);
                }
                else
                {
                    _g.RemoveEdge(holder, node);
                }
            }
            Paint();
        }
    }

    /// <summary>Apply the operations in order and return the cluster. Replies name nodes by number.</summary>
    public static Cluster Replicate(TracedGraph g, Tracer t, int n, int r, int w, int initial, List<Op> ops)
    {
        var cluster = new Cluster(g, t, n, r, w, initial);
        foreach (Op op in ops)
        {
            switch (op.Kind)
            {
                case "write":
                    cluster.Write(op.Value, op.Replies);
                    break;
                case "read":
                    cluster.Read(op.Replies);
                    break;
                case "down":
                    cluster.Fail(op.Node);
                    break;
                default:
                    cluster.Recover(op.Node);
                    break;
            }
        }
        return cluster;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Up to date");
        t.Legend("rejected", "Stale");
        t.Legend("frontier", "Holds a hint");
        t.Legend("pivot", "Down");
        TracedGraph g = t.Graph("ring", input.GetProperty("graph"));
        List<string> labels = Enumerable.Range(0, g.Size).Select(g.Label).ToList();
        var ops = new List<Op>();
        foreach (JsonElement item in input.GetProperty("ops").EnumerateArray())
        {
            string kind = item.GetProperty("op").GetString()!;
            if (kind == "write" || kind == "read")
            {
                List<int> replies = item.GetProperty("replies").EnumerateArray().Select(name => labels.IndexOf(name.GetString()!)).ToList();
                int value = item.TryGetProperty("value", out JsonElement v) ? v.GetInt32() : 0;
                ops.Add(new Op(kind, value, replies, -1));
            }
            else
            {
                ops.Add(new Op(kind, 0, [], labels.IndexOf(item.GetProperty("node").GetString()!)));
            }
        }
        Replicate(g, t, input.GetProperty("n").GetInt32(), input.GetProperty("r").GetInt32(), input.GetProperty("w").GetInt32(),
            input.GetProperty("initial").GetInt32(), ops);
    }
}
