// Isolation forest: cut the plane at random until every point stands alone; the points that are cut off soonest are the anomalies.
//
// Each tree picks a coordinate at random and a cut at random between the smallest and largest value of that
// coordinate, splits the points in two, and carries on in each half. A point far from the rest is likely to be
// separated by one of the first cuts; a point in a dense cluster needs many. The number of cuts it takes, the
// path length, averaged over several trees and compared with what a random point of a sample this size would
// need, gives the anomaly score 2^-(average / c(n)): near 1 for anomalies, near 1/2 or below for ordinary points.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class IsolationForest
{
    private const double Euler = 0.5772156649015329;
    private const double Ln2 = 0.6931471805599453;

    /// <summary>c(n): the average path length of an unsuccessful search in a binary search tree of n points.</summary>
    public static double AveragePath(int n)
    {
        if (n <= 1)
        {
            return 0.0;
        }
        double harmonic = Fmath.Log(n - 1.0) + Euler;
        return 2.0 * harmonic - 2.0 * (n - 1.0) / n;
    }

    private sealed class Forest(TracedPlane plane, TracedGrid lengths, List<int> points, Prng prng, int maxDepth)
    {
        private int _cuts; // cuts drawn in the current tree

        /// <summary>Isolate the points <paramref name="members"/> (indices into the data) inside box = [x_lo, x_hi, y_lo, y_hi].</summary>
        public void Grow(int tree, List<int> members, double[] box, int depth)
        {
            if (members.Count == 1 || depth == maxDepth)
            {
                Leaf(tree, members, depth);
                return;
            }
            var lo = new double[2];
            var hi = new double[2];
            for (int a = 0; a < 2; a++)
            {
                lo[a] = Coordinate(members[0], a);
                hi[a] = lo[a];
                foreach (int i in members)
                {
                    double value = Coordinate(i, a);
                    lo[a] = Math.Min(lo[a], value);
                    hi[a] = Math.Max(hi[a], value);
                }
            }
            if (lo[0] == hi[0] && lo[1] == hi[1])
            {
                Leaf(tree, members, depth); // identical points: no cut can separate them
                return;
            }
            int axis = prng.NextInt(2);
            if (lo[axis] == hi[axis])
            {
                axis = 1 - axis; // every point has the same value here: cut the other way
            }
            double cut = lo[axis] + prng.NextDouble() * (hi[axis] - lo[axis]);
            Draw(axis, cut, box);
            var left = new List<int>();
            var right = new List<int>();
            foreach (int i in members)
            {
                if (Coordinate(i, axis) < cut)
                {
                    left.Add(i);
                }
                else
                {
                    right.Add(i);
                }
            }
            double[] leftBox = (double[])box.Clone();
            double[] rightBox = (double[])box.Clone();
            leftBox[2 * axis + 1] = cut;
            rightBox[2 * axis] = cut;
            if (left.Count > 0)
            {
                Grow(tree, left, leftBox, depth + 1);
            }
            if (right.Count > 0)
            {
                Grow(tree, right, rightBox, depth + 1);
            }
        }

        private double Coordinate(int i, int axis) => axis == 0 ? plane.X(points[i]) : plane.Y(points[i]);

        /// <summary>Show the cut as a segment across the box it splits.</summary>
        private void Draw(int axis, double cut, double[] box)
        {
            _cuts++;
            List<(double X, double Y)> ends = axis == 0 ? [(cut, box[2]), (cut, box[3])] : [(box[0], cut), (box[1], cut)];
            plane.Path($"cut {_cuts}", ends);
        }

        /// <summary>The points that reached this leaf: their path length is the depth, plus c(size) if several remain.</summary>
        private void Leaf(int tree, List<int> members, int depth)
        {
            double length = depth + AveragePath(members.Count);
            foreach (int i in members)
            {
                plane.Probe(points[i]);
                lengths.SetReal(i, tree, length);
            }
        }

        /// <summary>Remove the cuts of the tree just finished.</summary>
        public void Clear()
        {
            for (int k = 1; k <= _cuts; k++)
            {
                plane.Path($"cut {k}", []);
            }
            _cuts = 0;
        }
    }

    /// <summary>Grow the trees, then score every point from its average path length. Returns the scores.</summary>
    public static List<double> Isolate(
        TracedPlane plane, TracedGrid lengths, Tracer t, List<int> points, int trees, ulong seed, int maxDepth, double threshold)
    {
        var forest = new Forest(plane, lengths, points, new Prng(seed), maxDepth);
        int n = points.Count;
        double[] whole = [plane.XMin, plane.XMax, plane.YMin, plane.YMax];
        for (int tree = 0; tree < trees; tree++)
        {
            t.Set("tree", tree + 1);
            if (tree > 0)
            {
                forest.Clear();
            }
            forest.Grow(tree, Enumerable.Range(0, n).ToList(), whole, 0);
        }
        double norm = AveragePath(n);
        t.Set("c(n)", norm);
        var scores = new List<double>();
        for (int i = 0; i < n; i++)
        {
            double total = 0.0;
            for (int tree = 0; tree < trees; tree++)
            {
                total += lengths.RealValue(i, tree);
            }
            double mean = total / trees;
            lengths.SetReal(i, trees, mean);
            double score = norm > 0.0 ? Fmath.Exp(-mean / norm * Ln2) : 0.5;
            lengths.SetReal(i, trees + 1, score);
            scores.Add(score);
            if (score > threshold)
            {
                plane.Mark(points[i], "target");
                lengths.Mark(i, trees + 1, "target");
            }
        }
        return scores;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Anomaly");
        TracedPlane plane = t.Plane("data", input.GetProperty("plane"));
        var names = new List<string>();
        var points = new List<int>();
        foreach (JsonElement item in input.GetProperty("points").EnumerateArray())
        {
            names.Add(((char)('A' + names.Count)).ToString());
            points.Add(plane.Add(item[0].GetDouble(), item[1].GetDouble(), names[^1]));
        }
        int trees = input.GetProperty("trees").GetInt32();
        var columns = Enumerable.Range(1, trees).Select(k => $"tree {k}").Append("mean").Append("score").ToList();
        TracedGrid lengths = t.Table("path lengths", names, columns);
        Isolate(plane, lengths, t, points, trees, input.GetProperty("seed").GetUInt64(), input.GetProperty("max_depth").GetInt32(),
            input.GetProperty("threshold").GetDouble());
    }
}
