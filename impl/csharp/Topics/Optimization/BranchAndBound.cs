// Branch and bound for the 0/1 knapsack: search the tree of take-or-skip choices, pruning every branch whose
// bound cannot beat the best packing found.
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

/// <summary>Items already sorted by value per unit of weight, and the search over them.</summary>
public sealed class BranchAndBound(TracedGrid items, TracedNodes nodes, Tracer t, string[] labels, int[] weights,
    int[] values, int capacity)
{
    private readonly List<bool> _taken = []; // the choices on the way down to the node being explored

    /// <summary>The incumbent: the most valuable packing found so far (the empty one to begin with).</summary>
    public int Best { get; private set; }

    /// <summary>The choices on the way down to the incumbent.</summary>
    public List<bool> BestTaken { get; private set; } = [];

    /// <summary>Item numbers, the most valuable per unit of weight first. Equal ratios keep their input order.</summary>
    public static int[] ByValuePerWeight(int[] weights, int[] values)
    {
        int[] order = Enumerable.Range(0, weights.Length).ToArray();
        for (int i = 1; i < order.Length; i++)
        {
            // values[a] / weights[a] > values[b] / weights[b], compared without division
            for (int k = i; k > 0 && values[order[k]] * weights[order[k - 1]] > values[order[k - 1]] * weights[order[k]]; k--)
            {
                (order[k], order[k - 1]) = (order[k - 1], order[k]);
            }
        }
        return order;
    }

    /// <summary>
    /// The fractional relaxation: fill the room left greedily and take a fraction of the first item that does
    /// not fit. No packing below this node can be worth more. Values are whole numbers, so the bound is rounded down.
    /// </summary>
    public int Bound(int level, int weight, int value)
    {
        int room = capacity - weight;
        int total = value;
        int k = level;
        while (k < weights.Length && weights[k] <= room)
        {
            room -= weights[k];
            total += values[k];
            k++;
        }
        if (k < weights.Length)
        {
            total += values[k] * room / weights[k];
        }
        return total;
    }

    /// <summary>Explore the node that has decided the first <paramref name="level"/> items, holding this weight and value.</summary>
    public void Search(TracedNode node, int level, int weight, int value)
    {
        node.Mark("active");
        if (value > Best)
        {
            // Every node is a packing that fits: the items taken so far.
            Best = value;
            BestTaken = [.. _taken];
            t.Set("best", Best);
        }
        if (level == weights.Length)
        {
            node.Mark("visited");
            return;
        }
        int bound = Bound(level, weight, value);
        node.Note($"≤{bound}");
        if (bound == value)
        {
            // No item below fits in the room left, so this node's packing is the best its branch holds.
            t.Note("Nothing more fits below this node: its packing is complete");
            node.Mark("visited");
            return;
        }
        if (bound <= Best)
        {
            t.Note($"Bound {bound} cannot beat the best packing, {Best}: prune");
            node.Mark("rejected");
            return;
        }

        items.Mark(level, 0, "active");
        string label = labels[level];
        if (weight + weights[level] <= capacity)
        {
            int taken = value + values[level];
            TracedNode take = nodes.Create(taken, $"+{label} {taken}");
            node.SetLeft(take);
            _taken.Add(true);
            Search(take, level + 1, weight + weights[level], taken);
            _taken.RemoveAt(_taken.Count - 1);
        }
        else
        {
            // Taking the item would break the weight limit: that branch does not exist.
            TracedNode heavy = nodes.Create(value, $"+{label} over");
            node.SetLeft(heavy);
            heavy.Mark("rejected");
        }
        TracedNode skip = nodes.Create(value, $"-{label} {value}");
        node.SetRight(skip);
        _taken.Add(false);
        Search(skip, level + 1, weight, value);
        _taken.RemoveAt(_taken.Count - 1);
        items.Mark(level, 0, "idle");
        node.Mark("visited");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        JsonElement[] given = input.GetProperty("items").EnumerateArray().ToArray();
        int capacity = input.GetProperty("capacity").GetInt32();
        int[] order = ByValuePerWeight(given.Select(item => item.GetProperty("weight").GetInt32()).ToArray(),
            given.Select(item => item.GetProperty("value").GetInt32()).ToArray());
        string[] labels = order.Select(k => given[k].GetProperty("label").GetString()!).ToArray();
        int[] weights = order.Select(k => given[k].GetProperty("weight").GetInt32()).ToArray();
        int[] values = order.Select(k => given[k].GetProperty("value").GetInt32()).ToArray();
        TracedGrid items = t.Table("items", labels, ["weight", "value", "value per weight"]);
        for (int r = 0; r < order.Length; r++)
        {
            items.Set(r, 0, weights[r]);
            items.Set(r, 1, values[r]);
            items.SetReal(r, 2, (double)values[r] / weights[r]);
        }
        t.Set("capacity", capacity);
        t.Legend("rejected", "Pruned");
        t.Legend("path", "Best packing");
        TracedNodes nodes = t.Nodes("search tree", "tree");
        var knapsack = new BranchAndBound(items, nodes, t, labels, weights, values, capacity);
        t.Set("best", 0);
        TracedNode root = nodes.Create(0, "start 0");
        knapsack.Search(root, 0, 0, 0);

        // The answer: the path from the root down to the node that set the final incumbent.
        TracedNode node = root;
        node.Mark("path");
        foreach (bool taken in knapsack.BestTaken)
        {
            node = (taken ? node.Left : node.Right)!;
            node.Mark("path");
        }
        t.Note($"Best packing: value {knapsack.Best}");
    }
}
