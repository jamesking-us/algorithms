// Decision tree: classify points by asking one "is this coordinate below that threshold?" question after another.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

/// <summary>A classification tree over points of the plane, grown greedily by Gini impurity.</summary>
public sealed class DecisionTree(TracedPlane plane, TracedNodes tree, Tracer t, List<int> points, List<int> labels, int maxDepth)
{
    private static readonly string[] Axes = ["x", "y"];

    /// <summary>What one node of the tree does: the test `axis &lt; threshold`, or in a leaf (axis -1) only a prediction.</summary>
    public readonly record struct Rule(int Axis, double Threshold, int Prediction);

    /// <summary>The part of the plane that reaches a node.</summary>
    public readonly record struct Box(double XLow, double XHigh, double YLow, double YHigh);

    private readonly int _classes = labels.Max() + 1;
    private readonly List<Rule> _rules = []; // indexed by node id
    private int _splits;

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

    /// <summary>The class with the most points; the earliest of several equally common.</summary>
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

    /// <summary>How many of the points belong to each class.</summary>
    private int[] Count(IEnumerable<int> members)
    {
        int[] counts = new int[_classes];
        foreach (int i in members)
        {
            counts[labels[i]]++;
        }
        return counts;
    }

    /// <summary>
    /// Try a threshold halfway between each two neighbouring values on each axis and keep the purest split.
    /// The impurity of a split is the Gini impurity of its two sides, weighted by their sizes.
    /// Of equally good splits the first one tried wins. Null if every point is in the same place.
    /// </summary>
    private Rule? BestSplit(List<int> members, Box box)
    {
        Rule? best = null;
        double bestImpurity = 0.0;
        for (int axis = 0; axis < 2; axis++)
        {
            List<double> values = members.Select(i => Coordinate(i, axis)).Distinct().Order().ToList();
            for (int k = 0; k + 1 < values.Count; k++)
            {
                double threshold = (values[k] + values[k + 1]) / 2.0;
                int[] below = Count(members.Where(i => Coordinate(i, axis) < threshold));
                int[] above = Count(members.Where(i => Coordinate(i, axis) >= threshold));
                double impurity = (below.Sum() * Gini(below) + above.Sum() * Gini(above)) / members.Count;
                plane.Path("candidate", Boundary(axis, threshold, box));
                t.Set("impurity", impurity);
                if (best is null || impurity < bestImpurity)
                {
                    best = new Rule(axis, threshold, -1);
                    bestImpurity = impurity;
                    plane.Path("best so far", Boundary(axis, threshold, box), state: "path");
                }
            }
        }
        if (best is not null)
        {
            plane.Path("candidate", []);
            plane.Path("best so far", []);
            t.Set("impurity", bestImpurity);
        }
        return best;
    }

    /// <summary>Build the subtree for the points <paramref name="members"/>, which all lie in <paramref name="box"/>, and hang it under <paramref name="parent"/>.</summary>
    public TracedNode Grow(List<int> members, Box box, int depth, TracedNode? parent, string side)
    {
        t.Enter("grow", [("depth", depth), ("points", members.Count)]);
        plane.Path("region", Outline(box), closed: true, state: "active");
        int[] counts = Count(members);
        int prediction = Majority(counts);
        Rule? split = null;
        if (counts[prediction] < members.Count && depth < maxDepth)
        {
            split = BestSplit(members, box);
        }

        if (split is not Rule rule)
        {
            // A leaf: every point that arrives here is given the class most common among the training points.
            TracedNode leaf = tree.Create(members.Count, (prediction + 1).ToString());
            leaf.Note(counts[prediction] + " of " + members.Count);
            leaf.Mark("done");
            _rules.Add(new Rule(-1, 0.0, prediction));
            parent?.SetChild(side, leaf);
            t.Exit();
            return leaf;
        }

        string test = Axes[rule.Axis] + " < " + Decimal(rule.Threshold);
        TracedNode node = tree.Create(members.Count, test);
        _rules.Add(rule with { Prediction = prediction });
        parent?.SetChild(side, node);
        _splits++;
        plane.Path("split " + _splits + ": " + test, Boundary(rule.Axis, rule.Threshold, box));

        // Points that pass the test go left, the rest go right, and each side is grown on its own.
        List<int> below = members.Where(i => Coordinate(i, rule.Axis) < rule.Threshold).ToList();
        List<int> above = members.Where(i => Coordinate(i, rule.Axis) >= rule.Threshold).ToList();
        if (rule.Axis == 0)
        {
            Grow(below, box with { XHigh = rule.Threshold }, depth + 1, node, "left");
            Grow(above, box with { XLow = rule.Threshold }, depth + 1, node, "right");
        }
        else
        {
            Grow(below, box with { YHigh = rule.Threshold }, depth + 1, node, "left");
            Grow(above, box with { YLow = rule.Threshold }, depth + 1, node, "right");
        }
        t.Exit();
        return node;
    }

    /// <summary>Walk from the root to a leaf, going left whenever the node's test passes. A <paramref name="name"/> shows the walk.</summary>
    public int Predict(TracedNode root, double x, double y, string? name = null)
    {
        TracedNode node = root;
        while (true)
        {
            if (name is not null)
            {
                tree.Pointer(name, node);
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

    /// <summary>How many of the training points the tree gets wrong.</summary>
    public int TrainingErrors(TracedNode root)
    {
        int wrong = 0;
        for (int i = 0; i < points.Count; i++)
        {
            if (Predict(root, Coordinate(i, 0), Coordinate(i, 1)) != labels[i])
            {
                wrong++;
            }
        }
        return wrong;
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
        TracedNodes tree = t.Nodes("tree", "tree");
        int maxDepth = input.GetProperty("max_depth").GetInt32();
        t.Set("depth limit", maxDepth);

        var model = new DecisionTree(plane, tree, t, points, labels, maxDepth);
        var whole = new Box(plane.XMin, plane.XMax, plane.YMin, plane.YMax);
        TracedNode root = model.Grow(Enumerable.Range(0, points.Count).ToList(), whole, 0, null, "");
        plane.Path("region", []);
        t.Set("impurity", null);
        t.Set("training errors", model.TrainingErrors(root));

        JsonElement queries = input.GetProperty("queries");
        foreach (JsonElement at in queries.EnumerateArray())
        {
            int query = plane.Add(at[0].GetDouble(), at[1].GetDouble(), "query", "diamond");
            int answer = model.Predict(root, at[0].GetDouble(), at[1].GetDouble(), "query");
            plane.Group(query, answer);
        }
        if (queries.GetArrayLength() > 0)
        {
            tree.Drop("query");
        }
    }
}
