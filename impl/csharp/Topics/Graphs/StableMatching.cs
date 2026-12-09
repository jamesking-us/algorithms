// Stable matching (Gale-Shapley): free proposers propose in order of preference, and each receiver keeps the best offer so far.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class StableMatching
{
    /// <summary>
    /// Proposers are nodes 0 to n - 1 of the graph and receivers nodes n to 2n - 1.
    /// proposerRanks[p][r] is how proposer p ranks receiver r (1 is the favourite), and
    /// receiverRanks[r][p] how receiver r ranks proposer p. Both are tables on screen.
    /// </summary>
    private sealed class Matchmaking
    {
        private readonly TracedGraph _g;
        private readonly Tracer _t;
        private readonly int _n;
        private readonly TracedGrid _proposerRanks;
        private readonly TracedGrid _receiverRanks;
        private readonly int[][] _choices;
        private readonly int[] _nextChoice; // how far down their list each proposer has gone
        private readonly int[] _partner; // the node each node is engaged to, or -1

        public Matchmaking(TracedGraph g, Tracer t, TracedGrid proposerRanks, TracedGrid receiverRanks)
        {
            _g = g;
            _t = t;
            _n = g.Size / 2;
            _proposerRanks = proposerRanks;
            _receiverRanks = receiverRanks;
            // Each proposer's receivers, favourite first, read off their row of the table.
            _choices = new int[_n][];
            for (int p = 0; p < _n; p++)
            {
                _choices[p] = new int[_n];
                for (int r = 0; r < _n; r++)
                {
                    _choices[p][proposerRanks.Value(p, r) - 1] = r;
                }
            }
            _nextChoice = new int[_n];
            _partner = Enumerable.Repeat(-1, g.Size).ToArray();
        }

        /// <summary>Propose until everyone is engaged. Returns each proposer's receiver (0 to n - 1) and the number of proposals.</summary>
        public (List<int> Matched, int Proposals) Run()
        {
            TracedQueue free = _t.Queue("free", of: "g");
            for (int p = 0; p < _n; p++)
            {
                free.Push(p);
            }
            int proposals = 0;
            while (!free.IsEmpty)
            {
                int p = free.Pop();
                int r = _choices[p][_nextChoice[p]]; // the best receiver p has not yet proposed to
                _nextChoice[p]++;
                int receiver = _n + r;
                int rank = _proposerRanks.Get(p, r);
                _g.Inspect(p, receiver);
                proposals++;
                _t.Set("proposals", proposals);
                int offer = _receiverRanks.Get(r, p);
                int current = _partner[receiver];
                if (current == -1)
                {
                    Engage(p, r, rank, offer);
                    continue;
                }
                int held = _receiverRanks.Get(r, current);
                if (offer < held)
                {
                    // The receiver trades up; the proposer left behind is free again and will try their next choice.
                    _partner[current] = -1;
                    _g.MarkEdge(current, receiver, "rejected");
                    _proposerRanks.Mark(current, r, "rejected");
                    _g.MarkNode(current, "idle");
                    _g.SetValue(current, null);
                    free.Push(current);
                    Engage(p, r, rank, offer);
                }
                else
                {
                    _g.MarkEdge(p, receiver, "rejected");
                    _proposerRanks.Mark(p, r, "rejected");
                    free.Push(p);
                }
            }
            return (Finish(), proposals);
        }

        /// <summary>Proposer p and receiver r are engaged, for now. Each node shows how it ranks its partner.</summary>
        private void Engage(int p, int r, int rank, int offer)
        {
            int receiver = _n + r;
            _partner[p] = receiver;
            _partner[receiver] = p;
            _g.MarkEdge(p, receiver, "frontier");
            _g.MarkNode(p, "visited");
            _g.MarkNode(receiver, "visited");
            _g.SetValue(p, rank);
            _g.SetValue(receiver, offer);
        }

        /// <summary>Make the engagements final, and add up how each side ranks its partners.</summary>
        private List<int> Finish()
        {
            int proposerTotal = 0;
            int receiverTotal = 0;
            var matched = new List<int>();
            for (int p = 0; p < _n; p++)
            {
                int r = _partner[p] - _n;
                matched.Add(r);
                _g.MarkEdge(p, _n + r, "path");
                _proposerRanks.Mark(p, r, "done");
                _receiverRanks.Mark(r, p, "done");
                _g.MarkNode(p, "done");
                _g.MarkNode(_n + r, "done");
                proposerTotal += _proposerRanks.Value(p, r);
                receiverTotal += _receiverRanks.Value(r, p);
            }
            _t.Set("proposers' ranks added up", proposerTotal);
            _t.Set("receivers' ranks added up", receiverTotal);
            return matched;
        }
    }

    /// <summary>Return each proposer's partner (0 to n - 1) in the proposer-optimal stable matching, and the number of proposals.</summary>
    public static (List<int> Matched, int Proposals) Match(TracedGraph g, Tracer t, TracedGrid proposerRanks, TracedGrid receiverRanks) =>
        new Matchmaking(g, t, proposerRanks, receiverRanks).Run();

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGraph g = t.Graph("g", input.GetProperty("graph"));
        TracedGrid proposerRanks = t.Grid("proposer ranks", input.GetProperty("proposer_ranks"));
        TracedGrid receiverRanks = t.Grid("receiver ranks", input.GetProperty("receiver_ranks"));
        Match(g, t, proposerRanks, receiverRanks);
    }
}
