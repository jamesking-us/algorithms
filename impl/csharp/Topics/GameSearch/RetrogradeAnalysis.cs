// Retrograde analysis: solve a game graph backwards from the end. A position where the player to
// move has no move is lost. Working back along the moves, a position with a move to a lost position
// is won, and a position whose every move leads to a won position is lost; a counter of the moves
// not yet known to lead to a won position finds those. Positions never labelled are draws: from them
// neither player can force a result, and play can go on for ever.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class RetrogradeAnalysis
{
    /// <summary>The outcome of a position for the player to move.</summary>
    public enum Outcome { Unknown, Won, Lost }

    /// <summary>The outcome of every position of the game graph <paramref name="g"/>, whose edges
    /// are the moves.</summary>
    public static Outcome[] Solve(TracedGraph g, Tracer t)
    {
        int n = g.Size;
        var predecessors = new List<int>[n]; // the positions with a move to each one
        for (int u = 0; u < n; u++)
        {
            predecessors[u] = [];
        }
        int[] unresolved = new int[n]; // moves from each position not yet known to lead to a won position
        foreach (var (u, v, _) in g.Edges)
        {
            predecessors[v].Add(u);
            unresolved[u]++;
        }
        var outcome = new Outcome[n];
        TracedQueue resolved = t.Queue("resolved", of: "game");
        for (int u = 0; u < n; u++)
        {
            g.SetValue(u, unresolved[u]);
            if (unresolved[u] == 0) // no move at all: the player to move has lost
            {
                outcome[u] = Outcome.Lost;
                g.MarkNode(u, "rejected");
                resolved.Push(u);
            }
        }
        while (!resolved.IsEmpty)
        {
            int v = resolved.Pop();
            foreach (int u in predecessors[v])
            {
                if (outcome[u] != Outcome.Unknown)
                {
                    continue;
                }
                g.Inspect(u, v);
                if (outcome[v] == Outcome.Lost) // u can move to v and leave the opponent lost
                {
                    outcome[u] = Outcome.Won;
                    g.MarkNode(u, "done");
                    g.MarkEdge(u, v, "path");
                    g.SetValue(u, null);
                    resolved.Push(u);
                }
                else // this move hands the opponent a win: one fewer move left to try
                {
                    unresolved[u]--;
                    g.SetValue(u, unresolved[u]);
                    if (unresolved[u] == 0)
                    {
                        outcome[u] = Outcome.Lost;
                        g.MarkNode(u, "rejected");
                        resolved.Push(u);
                    }
                }
            }
        }
        int draws = 0;
        for (int u = 0; u < n; u++)
        {
            if (outcome[u] == Outcome.Unknown)
            {
                g.MarkNode(u, "frontier");
                draws++;
            }
        }
        if (draws > 0)
        {
            t.Note($"{draws} positions are never labelled: each keeps a move that avoids losing, so they are draws");
        }
        else
        {
            t.Note("Every position is labelled won or lost: this game has no draws");
        }
        return outcome;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Won for the mover");
        t.Legend("rejected", "Lost for the mover");
        t.Legend("frontier", "Draw");
        t.Legend("path", "Winning move");
        Solve(t.Graph("game", input.GetProperty("graph")), t);
    }
}
