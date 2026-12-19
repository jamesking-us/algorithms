// Voting rules for aggregating judges: several judges each rank the same candidate answers, and a
// rule turns the rankings into one winner. Plurality counts first choices. The Borda count gives a
// candidate m - 1 points for each first place, m - 2 for each second, and so on. Instant runoff removes
// the candidate with the fewest first choices until one has a majority. The Condorcet winner beats every
// other candidate head to head; there may be none, when the majorities run in a cycle. Ties go to the
// candidate listed first.
//
// No language model runs here: the judges' rankings are given in the input.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class VotingRules
{
    private const int Plurality = 0, Borda = 1, Runoff = 2, Pairwise = 3; // columns of the scores table
    private static readonly string[] Ordinals = ["1st", "2nd", "3rd", "4th", "5th", "6th"];

    /// <summary>The candidate with the highest score among those given; ties go to the one listed first.</summary>
    private static int Best(int[] scores, List<int> candidates)
    {
        int winner = candidates[0];
        foreach (int c in candidates)
        {
            if (scores[c] > scores[winner])
            {
                winner = c;
            }
        }
        return winner;
    }

    public sealed class Election
    {
        private readonly Tracer _t;
        private readonly List<string> _names;
        private readonly List<int> _counts; // how many judges cast each kind of ballot
        private readonly List<List<int>> _rankings; // each ballot's candidates, best first
        private readonly int _judges;
        private readonly TracedGrid _ballots;
        private readonly TracedGrid _scores;
        private List<(int, int)> _marked = []; // ballot cells that carry a mark
        public bool[] Beaten = []; // has some candidate beaten this one head to head?

        public Election(List<string> names, List<int> counts, List<List<int>> rankings, List<string> extra, Tracer t)
        {
            _t = t;
            _names = names;
            _counts = counts;
            _rankings = rankings;
            _judges = counts.Sum();
            _ballots = t.Table("ballots", counts.Select(n => $"{n} judge{(n > 1 ? "s" : "")}").ToList(),
                Ordinals.Take(names.Count).ToList());
            for (int b = 0; b < rankings.Count; b++)
            {
                for (int place = 0; place < rankings[b].Count; place++)
                {
                    _ballots.SetText(b, place, names[rankings[b][place]]);
                }
            }
            _scores = t.Table("scores", names, new List<string> { "plurality", "Borda", "runoff", "pairwise wins" }.Concat(extra).ToList());
        }

        /// <summary>Count each ballot for its highest-ranked candidate still in the running.</summary>
        private int[] FirstChoices(List<int> remaining, int column)
        {
            var tally = new int[_names.Count];
            foreach (int c in remaining)
            {
                _scores.Set(c, column, 0);
            }
            for (int b = 0; b < _rankings.Count; b++)
            {
                int place = 0;
                while (!remaining.Contains(_rankings[b][place]))
                {
                    place++;
                }
                int top = _rankings[b][place];
                MarkBallot(b, place, "frontier");
                tally[top] += _counts[b];
                _scores.Set(top, column, tally[top]);
            }
            return tally;
        }

        public int PluralityWinner(List<int> remaining, int column)
        {
            int[] tally = FirstChoices(remaining, column);
            int winner = Best(tally, remaining);
            _scores.Mark(winner, column, "done");
            return winner;
        }

        public int BordaWinner()
        {
            int m = _names.Count;
            var points = new int[m];
            for (int c = 0; c < m; c++)
            {
                _scores.Set(c, Borda, 0);
            }
            for (int b = 0; b < _rankings.Count; b++)
            {
                for (int place = 0; place < m - 1; place++) // the last place earns nothing
                {
                    int c = _rankings[b][place];
                    points[c] += _counts[b] * (m - 1 - place);
                    _scores.Set(c, Borda, points[c]);
                }
            }
            int winner = Best(points, Enumerable.Range(0, m).ToList());
            _scores.Mark(winner, Borda, "done");
            return winner;
        }

        public int InstantRunoff()
        {
            List<int> remaining = Enumerable.Range(0, _names.Count).ToList();
            int round = 1;
            while (true)
            {
                _t.Set("runoff round", round);
                int[] tally = FirstChoices(remaining, Runoff);
                int leader = Best(tally, remaining);
                if (2 * tally[leader] > _judges || remaining.Count == 1)
                {
                    _scores.Mark(leader, Runoff, "done");
                    _t.Note($"Runoff round {round}: {_names[leader]} has {tally[leader]} of {_judges} first choices, a majority");
                    return leader;
                }
                int loser = remaining[0];
                foreach (int c in remaining)
                {
                    if (tally[c] <= tally[loser])
                    {
                        loser = c; // the fewest first choices; a tie removes the one listed last
                    }
                }
                remaining.Remove(loser);
                _scores.SetText(loser, Runoff, $"out {round}");
                _scores.Mark(loser, Runoff, "rejected");
                for (int b = 0; b < _rankings.Count; b++)
                {
                    MarkBallot(b, _rankings[b].IndexOf(loser), "rejected");
                }
                _t.Note($"Runoff round {round}: no majority, so {_names[loser]}, with the fewest first choices ({tally[loser]}), is removed and its ballots go to their next choice");
                round++;
            }
        }

        /// <summary>Fill in the head-to-head table and return the candidate who beats every other, or -1.</summary>
        public int CondorcetWinner(TracedGrid pairwise)
        {
            int m = _names.Count;
            var wins = new int[m];
            Beaten = new bool[m];
            for (int a = 0; a < m; a++)
            {
                for (int b = 0; b < m; b++)
                {
                    if (a == b)
                    {
                        pairwise.SetText(a, b, "-");
                        continue;
                    }
                    int prefer = 0;
                    for (int k = 0; k < _rankings.Count; k++)
                    {
                        if (_rankings[k].IndexOf(a) < _rankings[k].IndexOf(b))
                        {
                            prefer += _counts[k];
                        }
                    }
                    pairwise.Set(a, b, prefer);
                    if (2 * prefer > _judges)
                    {
                        pairwise.Mark(a, b, "done");
                        wins[a]++;
                        Beaten[b] = true;
                    }
                }
                _scores.Set(a, Pairwise, wins[a]);
            }
            for (int a = 0; a < m; a++)
            {
                if (wins[a] == m - 1)
                {
                    _scores.Mark(a, Pairwise, "done");
                    return a;
                }
            }
            return -1;
        }

        private void MarkBallot(int b, int place, string state)
        {
            _ballots.Mark(b, place, state);
            if (!_marked.Contains((b, place)))
            {
                _marked.Add((b, place));
            }
        }

        public void ClearBallotMarks()
        {
            foreach (var (b, place) in _marked)
            {
                _ballots.Mark(b, place, "idle");
            }
            _marked = [];
        }
    }

    /// <summary>Find the plurality, Borda, instant-runoff and Condorcet winners (-1 for none). With a
    /// spoiler, first find the plurality winner as if that candidate had not stood.</summary>
    public static int[] Elect(List<string> names, List<int> counts, List<List<int>> rankings, int spoiler, Tracer t)
    {
        List<string> extra = spoiler >= 0 ? [$"plurality without {names[spoiler]}"] : [];
        var election = new Election(names, counts, rankings, extra, t);
        List<int> everyone = Enumerable.Range(0, names.Count).ToList();
        int before = -1;
        if (spoiler >= 0)
        {
            List<int> without = everyone.Where(c => c != spoiler).ToList();
            before = election.PluralityWinner(without, Pairwise + 1);
            t.Set("plurality winner", names[before]);
            t.Note($"Without {names[spoiler]}, plurality elects {names[before]}");
            election.ClearBallotMarks();
        }
        int plurality = election.PluralityWinner(everyone, Plurality);
        t.Set("plurality winner", names[plurality]);
        if (spoiler >= 0 && plurality != before)
        {
            t.Note($"With {names[spoiler]} standing, plurality elects {names[plurality]}: a candidate who cannot win has changed the winner by splitting first choices");
        }
        election.ClearBallotMarks();
        int borda = election.BordaWinner();
        t.Set("Borda winner", names[borda]);
        int runoff = election.InstantRunoff();
        t.Set("runoff winner", names[runoff]);
        election.ClearBallotMarks();
        TracedGrid pairwise = t.Table("head to head", names, names);
        int condorcet = election.CondorcetWinner(pairwise);
        string summary = $"Plurality elects {names[plurality]}, the Borda count {names[borda]}, instant runoff {names[runoff]}";
        if (condorcet >= 0)
        {
            t.Set("Condorcet winner", names[condorcet]);
            t.Note($"{summary}; {names[condorcet]} beats every other candidate head to head");
        }
        else if (election.Beaten.All(b => b))
        {
            t.Set("Condorcet winner", "none");
            t.Note($"{summary}. Every candidate loses to some other head to head: the majorities form a cycle and there is no Condorcet winner");
        }
        else
        {
            t.Set("Condorcet winner", "none");
            t.Note($"{summary}. No candidate beats every other head to head, since some pairs tie, so there is no Condorcet winner");
        }
        return [plurality, borda, runoff, condorcet];
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Counted");
        t.Legend("done", "Wins");
        t.Legend("rejected", "Eliminated");
        List<string> names = input.GetProperty("candidates").EnumerateArray().Select(c => c.GetString()!).ToList();
        var counts = new List<int>();
        var rankings = new List<List<int>>();
        foreach (JsonElement ballot in input.GetProperty("ballots").EnumerateArray())
        {
            counts.Add(ballot.GetProperty("count").GetInt32());
            rankings.Add(ballot.GetProperty("ranking").GetString()!.Select(ch => names.IndexOf(ch.ToString())).ToList());
        }
        int spoiler = input.TryGetProperty("spoiler", out JsonElement s) ? names.IndexOf(s.GetString()!) : -1;
        Elect(names, counts, rankings, spoiler, t);
    }
}
