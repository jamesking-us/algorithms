// Random forest: grow several small decision trees, each on its own resample of the data and its own random features, and let them vote.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

/// <summary>Classification trees over points of the plane, each grown on a bootstrap sample with one random feature per split.</summary>
public sealed class RandomForest(TracedPlane plane, TracedNodes nodes, Tracer t, List<int> points, List<int> labels, int maxDepth, Prng prng)
{
    private static readonly string[] Axes = ["x", "y"];

    /// <summary>What one node of a tree does: the test `axis &lt; threshold`, or in a leaf (axis -1) only a prediction.</summary>
    public readonly record struct Rule(int Axis, double Threshold, int Prediction);

    /// <summary>The part of the plane that reaches a node.</summary>
    public readonly record struct Box(double XLow, double XHigh, double YLow, double YHigh);

    public int Classes { get; } = labels.Max() + 1;
    private readonly List<Rule> _rules = []; // indexed by node id
    private readonly List<TracedNode> _roots = [];
    private List<string> _lines = []; // the split lines of the tree being grown

    /// <summary>Gini impurity: the chance that two points drawn at random from the node are of different classes.</summary>
    public static double Gini(int[] counts)
    {
        int total = counts.Sum();
        double impurity = 1.0;
        foreach (int count in counts)
        {
            double share = (double)count / total;
            impurity -= share * share;
        }
        return impurity;
    }

    /// <summary>The class with the most votes or points; the earliest of several equally common.</summary>
    public static int Majority(int[] counts)
    {
        int best = 0;
        for (int c = 0; c < counts.Length; c++)
        {
            if (counts[c] > counts[best])
            {
                best = c;
            }
        }
        return best;
    }

    /// <summary>The number to two decimal places without trailing zeros, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        long hundredths = (long)Math.Floor(Math.Abs(value) * 100.0 + 0.5);
        string text = (hundredths / 100).ToString();
        if (hundredths % 100 != 0)
        {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0)
            {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /// <summary>The two ends of the line `axis = threshold` where it crosses the box.</summary>
    private static List<(double X, double Y)> Boundary(int axis, double threshold, Box box) =>
        axis == 0
            ? [(threshold, box.YLow), (threshold, box.YHigh)]
            : [(box.XLow, threshold), (box.XHigh, threshold)];

    private static List<(double X, double Y)> Outline(Box box) =>
        [(box.XLow, box.YLow), (box.XHigh, box.YLow), (box.XHigh, box.YHigh), (box.XLow, box.YHigh)];

    private double Coordinate(int i, int axis) => axis == 0 ? plane.X(points[i]) : plane.Y(points[i]);

    /// <summary>How many of the points belong to each class, counting a point drawn twice twice.</summary>
    private int[] Count(IEnumerable<int> members)
    {
        int[] counts = new int[Classes];
        foreach (int i in members)
        {
            counts[labels[i]]++;
        }
        return counts;
    }

    /// <summary>
    /// The threshold on one axis, halfway between two neighbouring values, that leaves the purest two sides.
    /// Of equally good thresholds the lowest wins. Null if every point has the same value on this axis.
    /// </summary>
    private double? BestThreshold(List<int> members, int axis)
    {
        List<double> values = members.Select(i => Coordinate(i, axis)).Distinct().Order().ToList();
        double? best = null;
        double bestImpurity = 0.0;
        for (int k = 0; k + 1 < values.Count; k++)
        {
            double threshold = (values[k] + values[k + 1]) / 2.0;
            int[] below = Count(members.Where(i => Coordinate(i, axis) < threshold));
            int[] above = Count(members.Where(i => Coordinate(i, axis) >= threshold));
            double impurity = (below.Sum() * Gini(below) + above.Sum() * Gini(above)) / members.Count;
            if (best is null || impurity < bestImpurity)
            {
                best = threshold;
                bestImpurity = impurity;
            }
        }
        return best;
    }

    private TracedNode Leaf(List<int> members, int[] counts, int prediction)
    {
        TracedNode node = nodes.Create(members.Count, (prediction + 1).ToString());
        node.Note(counts[prediction] + " of " + members.Count);
        node.Mark("done");
        _rules.Add(new Rule(-1, 0.0, prediction));
        return node;
    }

    /// <summary>Build the subtree for the sample <paramref name="members"/>, which all lie in <paramref name="box"/>, and hang it under <paramref name="parent"/>.</summary>
    private TracedNode Grow(List<int> members, Box box, int depth, TracedNode parent, string side)
    {
        t.Enter("grow", [("depth", depth), ("points", members.Count)]);
        plane.Path("region", Outline(box), closed: true, state: "active");
        int[] counts = Count(members);
        int prediction = Majority(counts);
        int axis = 0;
        double? threshold = null;
        if (counts[prediction] < members.Count && depth < maxDepth)
        {
            // The random part of a random forest: this split may only look at one feature, drawn at random.
            axis = prng.NextInt(2);
            t.Set("feature", Axes[axis]);
            threshold = BestThreshold(members, axis);
        }
        if (threshold is not double cut)
        {
            TracedNode leaf = Leaf(members, counts, prediction);
            parent.SetChild(side, leaf);
            t.Exit();
            return leaf;
        }

        string test = Axes[axis] + " < " + Decimal(cut);
        TracedNode node = nodes.Create(members.Count, test);
        _rules.Add(new Rule(axis, cut, prediction));
        parent.SetChild(side, node);
        string name = "tree " + (_roots.Count + 1) + ": " + test;
        _lines.Add(name);
        plane.Path(name, Boundary(axis, cut, box));

        List<int> below = members.Where(i => Coordinate(i, axis) < cut).ToList();
        List<int> above = members.Where(i => Coordinate(i, axis) >= cut).ToList();
        if (axis == 0)
        {
            Grow(below, box with { XHigh = cut }, depth + 1, node, "left");
            Grow(above, box with { XLow = cut }, depth + 1, node, "right");
        }
        else
        {
            Grow(below, box with { YHigh = cut }, depth + 1, node, "left");
            Grow(above, box with { YLow = cut }, depth + 1, node, "right");
        }
        t.Exit();
        return node;
    }

    /// <summary>The node that gathers the trees' votes is not a test.</summary>
    public void AddVoteNode() => _rules.Add(new Rule(-1, 0.0, 0));

    public TracedNode Root(int k) => _roots[k];

    /// <summary>Grow one more tree on a bootstrap sample: n points drawn at random with replacement. Returns which were drawn.</summary>
    public bool[] Plant(TracedNode vote, Box whole)
    {
        var sample = new List<int>();
        for (int k = 0; k < points.Count; k++)
        {
            sample.Add(prng.NextInt(points.Count));
        }
        bool[] drawn = new bool[points.Count];
        foreach (int i in sample)
        {
            drawn[i] = true;
        }
        // Points never drawn are "out of bag": this tree does not see them.
        List<int> outOfBag = Enumerable.Range(0, points.Count).Where(i => !drawn[i]).Select(i => points[i]).ToList();
        plane.MarkAll(points, "idle");
        plane.MarkAll(outOfBag, "rejected");
        t.Set("out of bag", outOfBag.Count);
        _lines = [];
        TracedNode root = Grow(sample, whole, 0, vote, "tree " + (_roots.Count + 1));
        _roots.Add(root);
        plane.Path("region", []);
        foreach (string name in _lines)
        {
            plane.Path(name, []);
        }
        return drawn;
    }

    /// <summary>Walk one tree from its root to a leaf, going left whenever the node's test passes. A <paramref name="name"/> shows the walk.</summary>
    public int PredictTree(TracedNode root, double x, double y, string? name = null)
    {
        TracedNode node = root;
        while (true)
        {
            if (name is not null)
            {
                nodes.Pointer(name, node);
            }
            Rule rule = _rules[node.Id];
            if (rule.Axis < 0)
            {
                return rule.Prediction;
            }
            double value = rule.Axis == 0 ? x : y;
            node = (value < rule.Threshold ? node.Left : node.Right)!;
        }
    }

    /// <summary>The fraction of the trees so far that vote for class 2 at (x, y).</summary>
    public double Share(double x, double y)
    {
        int votes = 0;
        foreach (TracedNode root in _roots)
        {
            if (PredictTree(root, x, y) == 1)
            {
                votes++;
            }
        }
        return (double)votes / _roots.Count;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var points = new List<int>();
        var labels = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            int label = item[2].GetInt32();
            int point = plane.Add(item[0].GetDouble(), item[1].GetDouble());
            plane.Group(point, label);
            points.Add(point);
            labels.Add(label);
        }
        int trees = input.GetProperty("trees").GetInt32();
        TracedNodes nodes = t.Nodes("forest", "tree");
        List<JsonElement> queries = input.GetProperty("queries").EnumerateArray().ToList();
        List<string> rows = Enumerable.Range(1, queries.Count).Select(q => "query " + q).ToList();
        List<string> columns = Enumerable.Range(1, trees).Select(k => "tree " + k).Append("forest").ToList();
        TracedGrid votes = t.Table("votes", rows, columns);
        int maxDepth = input.GetProperty("max_depth").GetInt32();
        t.Set("depth limit", maxDepth);

        var forest = new RandomForest(plane, nodes, t, points, labels, maxDepth, new Prng(input.GetProperty("seed").GetUInt64()));
        TracedNode vote = nodes.Create(trees, "vote");
        forest.AddVoteNode();
        var whole = new Box(plane.XMin, plane.XMax, plane.YMin, plane.YMax);
        var inBag = new List<bool[]>();
        for (int k = 0; k < trees; k++)
        {
            t.Set("tree", k + 1);
            inBag.Add(forest.Plant(vote, whole));
            plane.SetField(21, 21, forest.Share);
        }
        plane.MarkAll(points, "idle");
        t.Set("feature", null);

        // Each point is judged by the trees that never saw it: an honest estimate of the error on new data.
        int wrong = 0;
        int judged = 0;
        for (int i = 0; i < points.Count; i++)
        {
            int[] ballot = new int[forest.Classes];
            for (int k = 0; k < trees; k++)
            {
                if (!inBag[k][i])
                {
                    ballot[forest.PredictTree(forest.Root(k), plane.X(points[i]), plane.Y(points[i]))]++;
                }
            }
            if (ballot.Sum() > 0)
            {
                judged++;
                if (Majority(ballot) != labels[i])
                {
                    wrong++;
                }
            }
        }
        t.Set("out of bag", null);
        t.Set("out-of-bag errors", wrong + " of " + judged);

        for (int q = 0; q < queries.Count; q++)
        {
            double x = queries[q][0].GetDouble();
            double y = queries[q][1].GetDouble();
            int query = plane.Add(x, y, "query " + (q + 1), "diamond");
            int[] ballot = new int[forest.Classes];
            for (int k = 0; k < trees; k++)
            {
                int choice = forest.PredictTree(forest.Root(k), x, y, "query");
                votes.Set(q, k, choice + 1);
                ballot[choice]++;
            }
            int winner = Majority(ballot);
            votes.Set(q, trees, winner + 1);
            votes.Mark(q, trees, "done");
            plane.Group(query, winner);
        }
        if (queries.Count > 0)
        {
            nodes.Drop("query");
        }
    }
}
