// Knowledge distillation: a small student model learns from a teacher's whole probability table, not only from its top answer.
//
// The teacher is given: a table of scores, one per class, for every point. The student is softmax
// regression. It is trained twice from the same start: once on hard labels (the teacher's top class
// and nothing else) and once on the teacher's probabilities softened by a temperature.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class KnowledgeDistillation
{
    // The colour of group k on the plane is the colour of state Colours[k], so a region can match its points.
    private static readonly string[] Colours = ["tree", "active", "done"];
    private const int Loss = 0, Wrong = 1; // the columns of the results table

    /// <summary>The softmax of scores / temperature. A temperature above 1 moves probability from the top class to the others.</summary>
    public static double[] Soften(double[] scores, double temperature)
    {
        double top = scores.Max();
        double[] p = scores.Select(score => Fmath.Exp((score - top) / temperature)).ToArray();
        double total = 0.0;
        foreach (double value in p)
        {
            total += value;
        }
        return p.Select(value => value / total).ToArray();
    }

    /// <summary>The class with the highest score; the earliest of several equal.</summary>
    public static int TopClass(double[] scores)
    {
        int best = 0;
        for (int k = 1; k < scores.Length; k++)
        {
            if (scores[k] > scores[best])
            {
                best = k;
            }
        }
        return best;
    }

    /// <summary>Each class's score w_x·x + w_y·y + b at a position. Each row of weights is w_x, w_y, b.</summary>
    public static double[] StudentScores(double[][] weights, double x, double y) =>
        weights.Select(w => w[0] * x + w[1] * y + w[2]).ToArray();

    /// <summary>
    /// How far the student is from the teacher on these points: the average cross-entropy between
    /// the teacher's probabilities and the student's, both at temperature 1.
    /// </summary>
    public static double Distance(double[][] weights, List<(double X, double Y)> points, List<double[]> teacher)
    {
        double total = 0.0;
        for (int i = 0; i < points.Count; i++)
        {
            double[] z = StudentScores(weights, points[i].X, points[i].Y);
            double top = z.Max();
            double spread = 0.0;
            foreach (double score in z)
            {
                spread += Fmath.Exp(score - top);
            }
            double logSum = top + Fmath.Log(spread);
            double[] q = Soften(teacher[i], 1.0);
            for (int k = 0; k < z.Length; k++)
            {
                total += q[k] * (logSum - z[k]); // -q_k · log p_k, written so that it never asks for log(0)
            }
        }
        return total / points.Count;
    }

    /// <summary>The part of a convex polygon where a·x + b·y + c &gt;= 0 (one step of Sutherland-Hodgman).</summary>
    public static List<(double X, double Y)> Clip(List<(double X, double Y)> polygon, double a, double b, double c)
    {
        var kept = new List<(double X, double Y)>();
        for (int k = 0; k < polygon.Count; k++)
        {
            var (px, py) = polygon[k];
            var (qx, qy) = polygon[(k + 1) % polygon.Count];
            double pSide = a * px + b * py + c;
            double qSide = a * qx + b * qy + c;
            if (pSide >= 0.0)
            {
                kept.Add((px, py));
            }
            if ((pSide >= 0.0) != (qSide >= 0.0))
            {
                double share = pSide / (pSide - qSide);
                kept.Add((px + share * (qx - px), py + share * (qy - py)));
            }
        }
        return kept;
    }

    /// <summary>Where class k scores at least as high as every other class: the plane cut by one line per rival.</summary>
    public static List<(double X, double Y)> Region(TracedPlane plane, double[][] weights, int k)
    {
        List<(double X, double Y)> polygon =
        [
            (plane.XMin, plane.YMin), (plane.XMax, plane.YMin), (plane.XMax, plane.YMax), (plane.XMin, plane.YMax),
        ];
        for (int j = 0; j < weights.Length; j++)
        {
            if (j != k && polygon.Count > 0)
            {
                polygon = Clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1],
                    weights[k][2] - weights[j][2]);
            }
        }
        return polygon.Count >= 3 ? polygon : [];
    }

    /// <summary>What a training run needs besides its targets: the data and the step sizes.</summary>
    public sealed class Task
    {
        public List<(double X, double Y)> Points { get; } = [];
        public List<double[]> Teacher { get; } = []; // the teacher's scores for each training point
        public List<(double X, double Y)> HeldOut { get; } = [];
        public List<double[]> HeldOutTeacher { get; } = [];
        public double Rate { get; set; }
        public int Epochs { get; set; }
        public int Every { get; set; } = 1;
    }

    /// <summary>
    /// Gradient descent from all-zero weights on the cross-entropy between `targets` and the student's
    /// probabilities at `temperature`. Returns the weights, one row (w_x, w_y, b) per class.
    /// </summary>
    public static double[][] Train(string name, List<double[]> targets, double temperature, Task task, TracedPlane plane,
        TracedPlot chart, Tracer t)
    {
        int n = task.Points.Count;
        int classes = targets[0].Length;
        double[][] weights = Enumerable.Range(0, classes).Select(_ => new double[3]).ToArray();
        for (int epoch = 1; epoch <= task.Epochs; epoch++)
        {
            chart.Add(name, epoch - 1, Distance(weights, task.HeldOut, task.HeldOutTeacher));
            double[][] slopes = Enumerable.Range(0, classes).Select(_ => new double[3]).ToArray();
            for (int i = 0; i < n; i++)
            {
                var (x, y) = task.Points[i];
                double[] p = Soften(StudentScores(weights, x, y), temperature);
                for (int k = 0; k < classes; k++)
                {
                    // Softened scores have slopes 1/T as large; the customary factor T² keeps the step size comparable.
                    double error = (p[k] - targets[i][k]) * temperature;
                    slopes[k][0] += error * x;
                    slopes[k][1] += error * y;
                    slopes[k][2] += error;
                }
            }
            for (int k = 0; k < classes; k++)
            {
                for (int m = 0; m < 3; m++)
                {
                    weights[k][m] -= task.Rate * slopes[k][m] / n;
                }
            }
            if (epoch % task.Every == 0 || epoch == task.Epochs)
            {
                t.Set("epoch", epoch);
                for (int k = 0; k < classes; k++)
                {
                    plane.Path(name + ", class " + (k + 1), Region(plane, weights, k), closed: true, state: Colours[k]);
                }
            }
        }
        chart.Add(name, task.Epochs, Distance(weights, task.HeldOut, task.HeldOutTeacher));
        return weights;
    }

    /// <summary>Compare a trained student with the teacher on the held-out points. Returns the dots where their top classes differ.</summary>
    public static List<int> Judge(int row, double[][] weights, Task task, List<int> dots, TracedPlane plane,
        TracedGrid results)
    {
        var wrong = new List<int>();
        for (int i = 0; i < task.HeldOut.Count; i++)
        {
            double[] z = StudentScores(weights, task.HeldOut[i].X, task.HeldOut[i].Y);
            if (TopClass(z) != TopClass(task.HeldOutTeacher[i]))
            {
                wrong.Add(dots[i]);
            }
        }
        if (wrong.Count > 0)
        {
            plane.MarkAll(wrong, "rejected");
        }
        results.SetReal(row, Loss, Distance(weights, task.HeldOut, task.HeldOutTeacher));
        results.Set(row, Wrong, wrong.Count);
        return wrong;
    }

    /// <summary>The teacher's scores for one point of the input.</summary>
    private static double[] ScoresOf(JsonElement item) => item[2].EnumerateArray().Select(score => score.GetDouble()).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        int classes = input.GetProperty("train")[0][2].GetArrayLength();
        for (int k = 0; k < classes; k++)
        {
            t.Legend(Colours[k], "Class " + (k + 1));
        }
        t.Legend("rejected", "Disagrees with the teacher");
        t.Legend("pivot", "Hard-label student");
        double temperature = input.GetProperty("temperature").GetDouble();
        TracedPlane plane = t.Plane("points", input.GetProperty("plane"));
        var task = new Task();
        foreach (JsonElement item in input.GetProperty("train").EnumerateArray())
        {
            double[] scores = ScoresOf(item);
            int dot = plane.Add(item[0].GetDouble(), item[1].GetDouble());
            plane.Group(dot, TopClass(scores));
            task.Points.Add((item[0].GetDouble(), item[1].GetDouble()));
            task.Teacher.Add(scores);
        }
        var dots = new List<int>();
        foreach (JsonElement item in input.GetProperty("held_out").EnumerateArray())
        {
            double[] scores = ScoresOf(item);
            int dot = plane.Add(item[0].GetDouble(), item[1].GetDouble(), shape: "diamond");
            plane.Group(dot, TopClass(scores));
            task.HeldOut.Add((item[0].GetDouble(), item[1].GetDouble()));
            task.HeldOutTeacher.Add(scores);
            dots.Add(dot);
        }
        TracedPlot chart = t.Plot("distance from the teacher", ["hard labels", "soft targets"], "epoch", "held-out cross-entropy");
        TracedGrid results = t.Table("results", ["hard labels", "soft targets"], ["held-out loss", "disagreements"]);
        task.Rate = input.GetProperty("learning_rate").GetDouble();
        task.Epochs = input.GetProperty("epochs").GetInt32();
        task.Every = input.GetProperty("every").GetInt32();

        // Student 1: only the teacher's top class for each point, as a 1 among 0s.
        List<double[]> hard = task.Teacher
            .Select(scores => Enumerable.Range(0, classes).Select(k => k == TopClass(scores) ? 1.0 : 0.0).ToArray()).ToList();
        t.Set("temperature", 1);
        double[][] weights = Train("hard labels", hard, 1.0, task, plane, chart, t);
        List<int> wrong = Judge(0, weights, task, dots, plane, results);
        for (int k = 0; k < classes; k++) // this student's regions stay on screen, in one colour, to compare with the next
        {
            plane.Path("hard labels, class " + (k + 1), Region(plane, weights, k), closed: true, state: "pivot");
        }

        // Student 2: the same model from the same start, on the teacher's probabilities at the temperature.
        t.Note("The same student starts again from zero, now on the teacher's softened probabilities");
        if (wrong.Count > 0)
        {
            plane.MarkAll(wrong, "idle");
        }
        List<double[]> soft = task.Teacher.Select(scores => Soften(scores, temperature)).ToList();
        t.Set("temperature", temperature);
        weights = Train("soft targets", soft, temperature, task, plane, chart, t);
        Judge(1, weights, task, dots, plane, results);
    }
}
