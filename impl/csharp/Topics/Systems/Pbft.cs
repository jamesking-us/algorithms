// Practical Byzantine fault tolerance: 3f + 1 replicas agree on the order of client requests even when
// f of them lie. The primary of the current view assigns the request a sequence number in a pre-prepare.
// Every backup that accepts it says so to all the others in a prepare; a replica with the pre-prepare and
// 2f matching prepares is prepared, and says so in a commit. With 2f + 1 matching commits it executes the
// request. Any two sets of 2f + 1 replicas share an honest one, so two honest replicas can never execute
// different requests at the same number. If the request is not executed in time, the replicas move to the
// next view with the next primary (a view change, simplified here).
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class Pbft
{
    // The columns of the log.
    private const int PrePrepare = 0, PrepareA = 1, PrepareB = 2, CommitA = 3, CommitB = 4, Executed = 5, ViewChanges = 6;
    private static readonly string[] Digests = ["a", "b"]; // the two client requests waiting; a came first
    public const string None = "-";

    public sealed class Replicas
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly int _f;
        private readonly List<string>?[] _tells; // null for an honest replica, else what faulty i sends each replica
        private readonly TracedGrid _log;
        private readonly string[] _prePrepared;
        private readonly int[][] _prepares;
        private readonly int[][] _commits;
        private readonly string[] _prepared;
        private readonly string[] _executed;
        private List<(int, int)> _labelled = []; // links that carry a message label

        public int N { get; }

        public Replicas(TracedGraph g, Tracer t, int f, List<string>?[] tells)
        {
            _g = g;
            _t = t;
            _f = f;
            N = tells.Length;
            _tells = tells;
            _log = t.Table("log", Enumerable.Range(0, N).Select(g.Label).ToList(),
                ["pre-prepare", "prepare a", "prepare b", "commit a", "commit b", "executed", "view changes"]);
            _prePrepared = Enumerable.Repeat(None, N).ToArray();
            _prepares = Enumerable.Range(0, N).Select(_ => new int[2]).ToArray();
            _commits = Enumerable.Range(0, N).Select(_ => new int[2]).ToArray();
            _prepared = Enumerable.Repeat(None, N).ToArray();
            _executed = Enumerable.Repeat(None, N).ToArray();
            for (int i = 0; i < N; i++)
            {
                if (Faulty(i))
                {
                    g.MarkNode(i, "pivot");
                }
            }
        }

        public bool Faulty(int i) => _tells[i] != null;

        public string ExecutedBy(int i) => _executed[i];

        private void Send(int i, int j, string text)
        {
            _g.LabelEdge(i, j, text);
            if (!_labelled.Contains((i, j)) && !_labelled.Contains((j, i)))
            {
                _labelled.Add((i, j));
            }
        }

        private void ClearLinks()
        {
            foreach (var (i, j) in _labelled)
            {
                _g.LabelEdge(i, j, null);
            }
            _labelled = [];
        }

        /// <summary>Replica j logs one more message for the digest; return how many it now has.</summary>
        private int Count(int[][] counts, int column, int j, string digest)
        {
            int d = Array.IndexOf(Digests, digest);
            counts[j][d]++;
            _log.Set(j, column + d, counts[j][d]);
            return counts[j][d];
        }

        /// <summary>Replica i sends a prepare or commit to every other replica: an honest one sends the same
        /// digest to all and logs its own, a faulty one sends whatever its script says.</summary>
        private void Multicast(int i, string kind, string digest, int[][] counts, int column)
        {
            if (!Faulty(i))
            {
                Count(counts, column, i, digest);
            }
            for (int j = 0; j < N; j++)
            {
                if (j == i)
                {
                    continue;
                }
                string said = Faulty(i) ? _tells[i]![j] : digest;
                if (said == None)
                {
                    continue;
                }
                Send(i, j, $"{kind} {said}");
                if (!Faulty(j))
                {
                    Count(counts, column, j, said);
                }
            }
        }

        /// <summary>Pre-prepare, prepare and commit in one view, for sequence number 1.</summary>
        public void RunView(int view, string request)
        {
            int primary = view % N;
            _t.Set("view", view);
            _t.Set("primary", _g.Label(primary));
            if (!Faulty(primary))
            {
                _g.MarkNode(primary, "active");
            }
            // Pre-prepare: the primary proposes a request for sequence number 1.
            ClearLinks();
            if (!Faulty(primary))
            {
                _prePrepared[primary] = request;
                _log.SetText(primary, PrePrepare, request);
            }
            for (int j = 0; j < N; j++)
            {
                if (j == primary)
                {
                    continue;
                }
                string said = Faulty(primary) ? _tells[primary]![j] : request;
                if (said == None)
                {
                    continue;
                }
                Send(primary, j, $"pre-prepare {said}");
                if (!Faulty(j))
                {
                    _prePrepared[j] = said;
                    _log.SetText(j, PrePrepare, said);
                }
            }
            // Prepare: every backup that has a pre-prepare tells all the others.
            ClearLinks();
            for (int i = 0; i < N; i++)
            {
                if (i == primary)
                {
                    continue;
                }
                if (Faulty(i) || _prePrepared[i] != None)
                {
                    Multicast(i, "prepare", _prePrepared[i], _prepares, PrepareA);
                }
            }
            for (int j = 0; j < N; j++)
            {
                string digest = _prePrepared[j];
                if (!Faulty(j) && digest != None && _prepares[j][Array.IndexOf(Digests, digest)] >= 2 * _f)
                {
                    _prepared[j] = digest;
                    _g.MarkNode(j, "frontier");
                }
            }
            Summarise(_prepared, "prepared", $"the pre-prepare and 2f = {2 * _f} matching prepares");
            // Commit: every prepared replica tells all the others; 2f + 1 matching commits let it execute.
            ClearLinks();
            for (int i = 0; i < N; i++)
            {
                if (Faulty(i) || _prepared[i] != None)
                {
                    Multicast(i, "commit", _prepared[i], _commits, CommitA);
                }
            }
            for (int j = 0; j < N; j++)
            {
                string digest = _prepared[j];
                if (!Faulty(j) && digest != None && _executed[j] == None
                    && _commits[j][Array.IndexOf(Digests, digest)] >= 2 * _f + 1)
                {
                    _executed[j] = digest;
                    _log.SetText(j, Executed, digest);
                    _g.MarkNode(j, "done");
                }
            }
            Summarise(_executed, "executed", $"2f + 1 = {2 * _f + 1} matching commits");
        }

        /// <summary>Say which honest replicas reached a step, and with which request.</summary>
        private void Summarise(string[] outcome, string verb, string needs)
        {
            bool said = false;
            foreach (string digest in Digests)
            {
                List<string> names = Enumerable.Range(0, N).Where(j => !Faulty(j) && outcome[j] == digest).Select(_g.Label).ToList();
                if (names.Count > 0)
                {
                    _t.Note($"{string.Join(", ", names)} {verb} {digest}: {(names.Count == 1 ? "it has" : "each has")} {needs}");
                    said = true;
                }
            }
            if (!said)
            {
                _t.Note($"No honest replica has {needs} for one request: none has {verb} anything");
            }
        }

        /// <summary>Every replica that executed replies to the client, which accepts a result once f + 1
        /// replies match. Return the result, or "-".</summary>
        public string Reply()
        {
            var votes = new int[2];
            string result = None;
            for (int i = 0; i < N; i++)
            {
                if (Faulty(i) || _executed[i] == None)
                {
                    continue;
                }
                int d = Array.IndexOf(Digests, _executed[i]);
                votes[d]++;
                _t.Set("replies", $"a: {votes[0]}, b: {votes[1]}");
                if (votes[d] == _f + 1 && result == None)
                {
                    result = _executed[i];
                    _t.Set("client accepts", result);
                }
            }
            return result;
        }

        /// <summary>The honest replicas that have not executed ask the next primary to take over. With
        /// 2f + 1 such messages it starts the next view and re-proposes a request any of them had prepared,
        /// or else the oldest waiting request. Return that request, or "-" if the view change stalls.</summary>
        public string ViewChange(int view)
        {
            ClearLinks();
            int primary = (view + 1) % N;
            int votes = 0;
            string carried = None;
            for (int i = 0; i < N; i++)
            {
                if (Faulty(i) || _executed[i] != None)
                {
                    continue;
                }
                if (i != primary)
                {
                    Send(i, primary, $"view-change {view + 1}");
                }
                if (carried == None)
                {
                    carried = _prepared[i];
                }
                if (!Faulty(primary))
                {
                    votes++;
                    _log.Set(primary, ViewChanges, votes);
                }
            }
            if (Faulty(primary))
            {
                _t.Note($"{_g.Label(primary)}, the next primary, is faulty and ignores the view change: it stalls");
                return None;
            }
            if (votes < 2 * _f + 1)
            {
                _t.Note($"Only {votes} view-change messages reach {_g.Label(primary)}, fewer than 2f + 1 = {2 * _f + 1}: the view change stalls");
                return None;
            }
            string request = carried != None ? carried : Digests[0];
            _t.Note($"{_g.Label(primary)} has 2f + 1 = {2 * _f + 1} view-change messages: it becomes primary of view {view + 1} and proposes {request} again");
            // Everything logged in the old view is dropped; the new view starts clean.
            for (int j = 0; j < N; j++)
            {
                if (Faulty(j))
                {
                    continue;
                }
                foreach (int column in new[] { PrePrepare, PrepareA, PrepareB, CommitA, CommitB })
                {
                    _log.Clear(j, column);
                }
                _prePrepared[j] = None;
                _prepares[j] = new int[2];
                _commits[j] = new int[2];
                _prepared[j] = None;
                if (_executed[j] == None)
                {
                    _g.MarkNode(j, "idle");
                }
            }
            return request;
        }
    }

    /// <summary>Order one request. Return what each replica executed ("-" for none, and for every faulty one).</summary>
    public static string[] Order(TracedGraph g, Tracer t, int f, List<string>?[] tells)
    {
        var replicas = new Replicas(g, t, f, tells);
        string request = Digests[0];
        int view = 0;
        while (true)
        {
            replicas.RunView(view, request);
            replicas.Reply();
            List<int> honest = Enumerable.Range(0, replicas.N).Where(i => !replicas.Faulty(i)).ToList();
            if (honest.All(i => replicas.ExecutedBy(i) != None))
            {
                break;
            }
            if (view == replicas.N - 1)
            {
                t.Note("Every replica has had a turn as primary: give up");
                break;
            }
            t.Note($"Some honest replicas have not executed anything when their timers expire: they ask for view {view + 1}");
            request = replicas.ViewChange(view);
            if (request == None)
            {
                break;
            }
            view++;
        }
        string[] executed = Enumerable.Range(0, replicas.N).Select(replicas.ExecutedBy).ToArray();
        List<string> honestResults = Enumerable.Range(0, replicas.N).Where(i => !replicas.Faulty(i)).Select(i => executed[i]).ToList();
        if (honestResults.Contains(Digests[0]) && honestResults.Contains(Digests[1]))
        {
            t.Note("Honest replicas executed different requests at the same sequence number: with more than f faulty replicas the quorums no longer overlap in an honest one");
        }
        return executed;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Primary");
        t.Legend("frontier", "Prepared");
        t.Legend("done", "Executed");
        t.Legend("pivot", "Byzantine");
        TracedGraph g = t.Graph("replicas", input.GetProperty("graph"));
        var tells = new List<string>?[g.Size];
        List<string> labels = Enumerable.Range(0, g.Size).Select(g.Label).ToList();
        foreach (JsonElement liar in input.GetProperty("faulty").EnumerateArray())
        {
            int i = labels.IndexOf(liar.GetProperty("replica").GetString()!);
            tells[i] = liar.GetProperty("tells").EnumerateArray().Select(d => d.GetString()!).ToList();
        }
        Order(g, t, input.GetProperty("f").GetInt32(), tells);
    }
}
