// Tree search with a policy prior (PUCT): Monte Carlo tree search in which every move comes with a prior
// probability, and the rule that picks which move to look at next weighs that prior against what the search
// has found so far. The priors here are given in the input; in a real system a policy network supplies them.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class PuctTreeSearch
{
    /// <summary>
    /// Newton's method, written out so that every language computes the same digits: start above the root
    /// and step down until the steps stop getting smaller.
    /// </summary>
    public static double SquareRoot(double x)
    {
        if (x <= 0.0)
        {
            return 0.0;
        }
        double root = x > 1.0 ? x : 1.0;
        while (true)
        {
            double closer = 0.5 * (root + x / root);
            if (closer >= root)
            {
                return root;
            }
            root = closer;
        }
    }

    /// <summary>A number between 0 and 1 to two decimal places.</summary>
    private static string TwoPlaces(double value)
    {
        int hundredths = (int)(value * 100.0 + 0.5);
        return $"{hundredths / 100}.{hundredths / 10 % 10}{hundredths % 10}";
    }

    /// <summary>
    /// A puzzle as a tree of moves. Node 0 is the start. Every other node is the position after one more
    /// move and carries the prior probability of that move; a node with no moves is a finished line and
    /// carries its score, between 0 and 1.
    /// </summary>
    public sealed class Puzzle
    {
        public List<int> Parent { get; } = [];
        public List<string> Name { get; } = [];
        public List<double> Prior { get; } = [];
        public List<double> Score { get; } = [];
        public List<List<int>> Moves { get; } = [];

        public Puzzle(JsonElement nodes)
        {
            foreach (JsonElement node in nodes.EnumerateArray())
            {
                Parent.Add(node.GetProperty("parent").GetInt32());
                Name.Add(node.GetProperty("move").GetString()!);
                Prior.Add(node.GetProperty("prior").GetDouble());
                Score.Add(node.GetProperty("score").GetDouble());
                Moves.Add([]);
            }
            for (int node = 1; node < Parent.Count; node++)
            {
                Moves[Parent[node]].Add(node);
            }
        }

        /// <summary>The best score reachable from a node and the moves that reach it, by trying every line.</summary>
        public (double Score, List<int> Line) BestLine(int node)
        {
            if (Moves[node].Count == 0)
            {
                return (Score[node], []);
            }
            double bestScore = -1.0;
            List<int> best = [];
            foreach (int move in Moves[node])
            {
                (double score, List<int> line) = BestLine(move);
                if (score > bestScore)
                {
                    bestScore = score;
                    best = [move, .. line];
                }
            }
            return (bestScore, best);
        }
    }

    /// <summary>
    /// The search tree: for every position reached so far, how often it was visited and what the
    /// simulations through it scored in total.
    /// </summary>
    public sealed class PuctSearch
    {
        private readonly Puzzle _puzzle;
        private readonly double _exploration;
        private readonly Prng _prng;
        private readonly Tracer _t;
        private readonly double[] _total;
        private readonly bool[] _expanded;
        private readonly bool[] _changed; // visited since its note was last written
        private readonly TracedNodes _tree;

        public int[] Visits { get; }
        public TracedNode?[] View { get; }

        public PuctSearch(Puzzle puzzle, double exploration, Prng prng, Tracer t)
        {
            _puzzle = puzzle;
            _exploration = exploration;
            _prng = prng;
            _t = t;
            int count = puzzle.Parent.Count;
            Visits = new int[count];
            _total = new double[count];
            _expanded = new bool[count];
            _changed = new bool[count];
            _tree = t.Nodes("tree", "tree");
            View = new TracedNode?[count];
            View[0] = _tree.Create(0, "start");
        }

        /// <summary>The average score of the simulations through a node; 0 for a node not visited yet.</summary>
        public double Mean(int node) => Visits[node] > 0 ? _total[node] / Visits[node] : 0.0;

        /// <summary>
        /// What the search knows about a move plus what it is still owed: the mean so far, and a bonus that
        /// is proportional to the prior and shrinks each time the move is visited.
        /// </summary>
        public double Puct(int node)
        {
            int parent = _puzzle.Parent[node];
            double bonus = _puzzle.Prior[node] * SquareRoot(Visits[parent]) / (1 + Visits[node]);
            return Mean(node) + _exploration * bonus;
        }

        /// <summary>
        /// Walk down from the start by the highest PUCT score until a position not expanded yet, or a
        /// finished line. Returns the positions passed through.
        /// </summary>
        private List<int> Select()
        {
            int node = 0;
            List<int> path = [0];
            while (_expanded[node] && _puzzle.Moves[node].Count > 0)
            {
                List<int> moves = _puzzle.Moves[node];
                int best = moves[0];
                double bestScore = 0.0;
                foreach (int move in moves)
                {
                    double score = Puct(move);
                    _t.Set($"PUCT of {_puzzle.Name[move]}", (int)(score * 100.0 + 0.5) / 100.0);
                    if (move == moves[0] || score > bestScore)
                    {
                        best = move;
                        bestScore = score;
                    }
                }
                foreach (int move in moves)
                {
                    _t.Set($"PUCT of {_puzzle.Name[move]}", null);
                }
                node = best;
                View[node]!.Mark("active");
                path.Add(node);
            }
            return path;
        }

        /// <summary>Add a child for every move from the position, each labelled with its prior.</summary>
        private void Expand(int node)
        {
            List<int> moves = _puzzle.Moves[node];
            for (int k = 0; k < moves.Count; k++)
            {
                int move = moves[k];
                string label = $"{_puzzle.Name[move]} {(int)(_puzzle.Prior[move] * 100.0 + 0.5)}%";
                View[move] = _tree.Create(0, label);
                View[node]!.SetChild(k.ToString(), View[move]);
            }
            _expanded[node] = true;
        }

        /// <summary>Finish the line from a position with random moves and return its score.</summary>
        private double Playout(int node)
        {
            if (_puzzle.Moves[node].Count == 0)
            {
                _t.Note($"{_puzzle.Name[node]} is a finished line: it scores {TwoPlaces(_puzzle.Score[node])}");
                return _puzzle.Score[node];
            }
            string story = $"A random playout from {_puzzle.Name[node]}:";
            while (_puzzle.Moves[node].Count > 0)
            {
                List<int> moves = _puzzle.Moves[node];
                node = moves[_prng.NextInt(moves.Count)];
                story += $" {_puzzle.Name[node]}";
            }
            _t.Note($"{story}, which scores {TwoPlaces(_puzzle.Score[node])}");
            return _puzzle.Score[node];
        }

        /// <summary>Count the simulation, and add its score, in every position on the way down.</summary>
        private void BackUp(List<int> path, double value)
        {
            foreach (int node in path)
            {
                Visits[node]++;
                _total[node] += value;
                _changed[node] = true;
            }
        }

        /// <summary>
        /// Write visits and mean score beside every node that has been visited since the last time.
        /// A finished line scores the same every time, so only its visits are written.
        /// </summary>
        private void WriteNotes()
        {
            for (int node = 0; node < Visits.Length; node++)
            {
                if (_changed[node])
                {
                    _changed[node] = false;
                    if (_puzzle.Moves[node].Count > 0)
                    {
                        View[node]!.Note($"{Visits[node]}x {TwoPlaces(Mean(node))}");
                    }
                    else
                    {
                        View[node]!.Note($"{Visits[node]}x");
                    }
                }
            }
        }

        /// <summary>
        /// Run the simulations and return the first move visited most. The first `shown` are recorded in
        /// full; after that only new nodes are, and the counts are brought up to date every `reportEvery`.
        /// </summary>
        public int Search(int simulations, int shown, int reportEvery)
        {
            for (int simulation = 1; simulation <= simulations; simulation++)
            {
                bool reported = simulation <= shown || simulation % reportEvery == 0 || simulation == simulations;
                if (reported)
                {
                    _t.Set("simulation", simulation);
                }
                if (simulation > shown)
                {
                    _t.Pause();
                }
                List<int> path = Select();
                int leaf = path[^1];
                _t.Resume(); // a node must never be added unseen
                if (_puzzle.Moves[leaf].Count > 0 && !_expanded[leaf])
                {
                    Expand(leaf);
                }
                if (simulation > shown)
                {
                    _t.Pause();
                }
                double value = Playout(leaf);
                _t.Resume();
                BackUp(path, value);
                if (simulation <= shown)
                {
                    foreach (int node in path)
                    {
                        if (node != 0)
                        {
                            View[node]!.Mark("idle");
                        }
                    }
                }
                if (reported)
                {
                    WriteNotes();
                }
                if (simulation == shown && simulation < simulations)
                {
                    _t.Note("Later simulations repeat these steps. From here on only new nodes are shown as they "
                        + $"appear, and the counts are brought up to date every {reportEvery} simulations");
                }
            }
            List<int> first = _puzzle.Moves[0];
            int chosen = first[0];
            foreach (int move in first)
            {
                if (Visits[move] > Visits[chosen])
                {
                    chosen = move;
                }
            }
            return chosen;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "The path of this simulation");
        t.Legend("path", "Chosen move");
        t.Legend("target", "Best line");
        var puzzle = new Puzzle(input.GetProperty("nodes"));
        var search = new PuctSearch(puzzle, input.GetProperty("exploration").GetDouble(),
            new Prng(input.GetProperty("seed").GetUInt64()), t);
        int simulations = input.GetProperty("simulations").GetInt32();
        int chosen = search.Search(simulations, input.GetProperty("shown").GetInt32(),
            input.GetProperty("report_every").GetInt32());
        search.View[chosen]!.Mark("path");
        (double bestScore, List<int> line) = puzzle.BestLine(0);
        foreach (int node in line)
        {
            if (search.View[node] is not null && node != chosen)
            {
                search.View[node]!.Mark("target");
            }
        }
        string names = string.Join(" ", line.Select(node => puzzle.Name[node]));
        string verdict = line[0] == chosen
            ? "The search found its first move"
            : "The search chose a different first move";
        t.Note($"The search chooses {puzzle.Name[chosen]}, visited {search.Visits[chosen]} times in "
            + $"{simulations} simulations. Trying every line shows the best is {names}, which scores "
            + $"{TwoPlaces(bestScore)}. {verdict}");
    }
}
