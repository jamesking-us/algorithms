// A tournament tree (winner tree): merge k sorted runs by playing matches up a binary tree, and after each output replay only the matches on one path.
using System.Text.Json;
using Algoviz;

namespace Topics.Trees;

/// <summary>
/// A winner tree over k sorted runs, stored as a binary heap is.
/// Leaf r holds the head of run r: the smallest value of the run not yet output. Every inner
/// node holds the winner of the match between its two children, the smaller value, so the root
/// holds the smallest head of all. The number of leaves is k rounded up to a power of two;
/// the extra leaves hold runs that are empty from the start.
/// </summary>
public sealed class TournamentTree
{
    private const int Nobody = -1; // a node whose runs are all used up

    private readonly Tracer _t;
    private readonly int _k;
    private readonly int _leaves;
    private readonly List<TracedArray> _runs = [];
    private readonly int[] _cursor; // the position of each run's head
    private readonly TracedArray _tree;
    private readonly int[] _who; // which run each node's value came from
    private readonly int _total;
    private readonly TracedArray _output;
    private readonly List<int> _marked = []; // tree nodes the last replay marked

    public TournamentTree(Tracer t, int[][] runs)
    {
        _t = t;
        _k = runs.Length;
        _leaves = 1;
        while (_leaves < _k)
        {
            _leaves *= 2;
        }
        for (int r = 0; r < _k; r++)
        {
            _runs.Add(t.Array(RunName(r), runs[r]));
        }
        _cursor = new int[_k];
        _tree = t.Array("tree", new int[2 * _leaves - 1], "heap");
        _tree.Range("heap", 0, 2 * _leaves - 2);
        _who = Enumerable.Repeat(Nobody, 2 * _leaves - 1).ToArray();
        _total = runs.Sum(run => run.Length);
        _output = t.Array("output", new int[_total]);
        _output.Extent(0, _total);
    }

    private static string RunName(int r) => "run " + (char)('A' + r);

    /// <summary>Put each run's head in its leaf, then play every match from the bottom level up.</summary>
    public void Build()
    {
        _t.Note("Each leaf takes the head of its run");
        for (int r = 0; r < _leaves; r++)
        {
            LoadLeaf(r);
        }
        _t.Note("Play every match, from the last inner node back to the root: the smaller value wins");
        for (int node = _leaves - 2; node >= 0; node--)
        {
            Play(node);
        }
    }

    /// <summary>Output the root's value, take the next value from its run, and replay the matches on that leaf's path.</summary>
    public List<int> Merge()
    {
        var merged = new List<int>();
        while (_who[0] != Nobody)
        {
            int winner = _who[0];
            int value = _tree.Get(0);
            _output.Set(merged.Count, value);
            merged.Add(value);
            _runs[winner].Mark(_cursor[winner], "done");
            _cursor[winner]++;
            ClearMarks();
            _t.Set("winner", RunName(winner));
            int leaf = _leaves - 1 + winner;
            LoadLeaf(winner);
            int node = leaf;
            while (node > 0) // only the matches on the path from this leaf can change
            {
                node = (node - 1) / 2;
                Mark(node);
                Play(node);
            }
        }
        ClearMarks();
        _t.Note("Every run is used up: the merge is complete");
        return merged;
    }

    /// <summary>Leaf r takes the head of run r, or is out of the game if the run is used up.</summary>
    private void LoadLeaf(int r)
    {
        int leaf = _leaves - 1 + r;
        if (r < _k && _cursor[r] < _runs[r].Length)
        {
            _runs[r].Pointer("head", _cursor[r]);
            int head = _runs[r].Get(_cursor[r]);
            _tree.Set(leaf, head);
            _who[leaf] = r;
        }
        else
        {
            if (r < _k)
            {
                _runs[r].Pointer("head", -1);
            }
            _who[leaf] = Nobody;
            _tree.Set(leaf, 0);
            _tree.Mark(leaf, "rejected");
        }
    }

    /// <summary>The match at an inner node: the smaller of its children's values goes up; on a tie the left one.</summary>
    private void Play(int node)
    {
        int left = 2 * node + 1;
        int right = 2 * node + 2;
        if (_who[left] == Nobody && _who[right] == Nobody)
        {
            _who[node] = Nobody;
            _tree.Set(node, 0);
            _tree.Mark(node, "rejected");
            return;
        }
        int winner;
        if (_who[right] == Nobody)
        {
            winner = left; // a walkover: the right side has no runs left
        }
        else if (_who[left] == Nobody)
        {
            winner = right;
        }
        else if (_tree.Less(right, left))
        {
            winner = right;
        }
        else
        {
            winner = left;
        }
        _who[node] = _who[winner];
        int value = _tree.Get(winner);
        _tree.Set(node, value);
    }

    private void Mark(int node)
    {
        _tree.Mark(node, "active");
        _marked.Add(node);
    }

    /// <summary>Unmark the path the last replay walked, except nodes that are out of the game.</summary>
    private void ClearMarks()
    {
        foreach (int node in _marked)
        {
            if (_who[node] != Nobody)
            {
                _tree.Mark(node, "idle");
            }
        }
        _marked.Clear();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[][] runs = input.GetProperty("runs").EnumerateArray()
            .Select(run => run.EnumerateArray().Select(v => v.GetInt32()).ToArray()).ToArray();
        var tree = new TournamentTree(t, runs);
        tree.Build();
        tree.Merge();
    }
}
