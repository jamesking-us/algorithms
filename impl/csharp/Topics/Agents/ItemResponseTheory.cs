// Item response theory, one-parameter (Rasch) model: every system has an ability and every task a
// difficulty, on one scale, and the chance that a system passes a task is sigmoid(ability - difficulty).
// Fit both sets of numbers to a pass/fail matrix by gradient ascent on the log likelihood, then sort the
// matrix by them. A system is judged by which tasks it passed, not only by how many, so systems that ran
// different tasks can be compared. The matrix is invented; the fit is real.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class ItemResponseTheory
{
    public const int NotRun = -1; // a cell of the matrix for a task the system was not given
    public const double Rate = 0.2;
    private const int Epochs = 400;
    public const double Limit = 5.0; // abilities and difficulties are kept within -Limit..Limit
    private static readonly int[] Shown = [1, 2, 5, 10, 20, 50, 100, 200, 400]; // epochs after which the table is brought up to date
    private const double Surprise = 0.8; // a result is surprising when the model gave it less than 1 - Surprise

    /// <summary>The number to two decimal places, written the same way in every language.</summary>
    public static string Decimal(double value)
    {
        int hundredths = (int)(Math.Abs(value) * 100.0 + 0.5);
        string text = $"{hundredths / 100}.{hundredths % 100 / 10}{hundredths % 10}";
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    private static double Clamp(double value)
    {
        if (value > Limit)
        {
            return Limit;
        }
        if (value < -Limit)
        {
            return -Limit;
        }
        return value;
    }

    /// <summary>The log of the probability the model gives to the whole matrix: the sum, over every
    /// result, of the log of the probability it gave to what happened.</summary>
    public static double LogLikelihood(int[][] results, double[] ability, double[] difficulty)
    {
        double total = 0.0;
        for (int s = 0; s < ability.Length; s++)
        {
            for (int k = 0; k < difficulty.Length; k++)
            {
                if (results[s][k] == NotRun)
                {
                    continue;
                }
                double z = ability[s] - difficulty[k];
                double margin = results[s][k] == 1 ? z : -z;
                total -= Fmath.Log(1.0 + Fmath.Exp(-margin));
            }
        }
        return total;
    }

    /// <summary>One step of gradient ascent. The slope of the log likelihood in an ability is the
    /// system's passes minus the passes the model expected of it; in a difficulty it is the same for
    /// the task with the sign turned round.</summary>
    public static void Step(int[][] results, double[] ability, double[] difficulty)
    {
        var slopeAbility = new double[ability.Length];
        var slopeDifficulty = new double[difficulty.Length];
        for (int s = 0; s < ability.Length; s++)
        {
            for (int k = 0; k < difficulty.Length; k++)
            {
                if (results[s][k] == NotRun)
                {
                    continue;
                }
                double error = results[s][k] - Fmath.Sigmoid(ability[s] - difficulty[k]);
                slopeAbility[s] += error;
                slopeDifficulty[k] -= error;
            }
        }
        for (int s = 0; s < ability.Length; s++)
        {
            ability[s] = Clamp(ability[s] + Rate * slopeAbility[s]);
        }
        for (int k = 0; k < difficulty.Length; k++)
        {
            difficulty[k] = Clamp(difficulty[k] + Rate * slopeDifficulty[k]);
        }
    }

    /// <summary>Fit abilities and difficulties, both starting at zero. Return them.</summary>
    public static (double[] Ability, double[] Difficulty) Fit(int[][] results, TracedGrid table, TracedPlot chart, Tracer t)
    {
        int systems = results.Length;
        int tasks = results[0].Length;
        var ability = new double[systems];
        var difficulty = new double[tasks];
        chart.Add("log likelihood", 0, LogLikelihood(results, ability, difficulty));
        int shown = 0;
        for (int epoch = 1; epoch <= Epochs; epoch++)
        {
            Step(results, ability, difficulty);
            if (epoch <= 10 || epoch % 20 == 0)
            {
                chart.Add("log likelihood", epoch, LogLikelihood(results, ability, difficulty));
            }
            if (shown < Shown.Length && epoch == Shown[shown])
            {
                shown++;
                t.Set("epoch", epoch);
                for (int s = 0; s < systems; s++)
                {
                    table.SetReal(s, tasks + 1, Rounded(ability[s]));
                }
                for (int k = 0; k < tasks; k++)
                {
                    table.SetReal(systems, k, Rounded(difficulty[k]));
                }
            }
        }
        return (ability, difficulty);
    }

    /// <summary>The value to two decimal places, for a cell.</summary>
    public static double Rounded(double value)
    {
        int hundredths = (int)(Math.Abs(value) * 100.0 + 0.5);
        return value < 0.0 ? -hundredths / 100.0 : hundredths / 100.0;
    }

    /// <summary>How badly task k fits: the squared surprises of its results, divided by what the model
    /// expects them to add up to. About 1 is what the model predicts; well above it means the task's
    /// results go against the order the other tasks agree on.</summary>
    public static double Misfit(int[][] results, double[] ability, double[] difficulty, int k)
    {
        double surprise = 0.0;
        double expected = 0.0;
        for (int s = 0; s < ability.Length; s++)
        {
            if (results[s][k] == NotRun)
            {
                continue;
            }
            double p = Fmath.Sigmoid(ability[s] - difficulty[k]);
            surprise += (results[s][k] - p) * (results[s][k] - p);
            expected += p * (1.0 - p);
        }
        return expected > 0.0 ? surprise / expected : 0.0;
    }

    /// <summary>Positions in order of value, largest first; of two equal ones the earlier position
    /// first.</summary>
    public static List<int> Descending(IReadOnlyList<double> values)
    {
        var order = new List<int>();
        for (int i = 0; i < values.Count; i++)
        {
            int place = order.Count;
            while (place > 0 && values[order[place - 1]] < values[i])
            {
                place--;
            }
            order.Insert(place, i);
        }
        return order;
    }

    /// <summary>'1' is a pass, '0' a fail and '.' a task the system was not given.</summary>
    public static int[][] ReadMatrix(JsonElement rows) =>
        rows.EnumerateArray()
            .Select(row => row.GetString()!.Select(ch => ch == '1' ? 1 : ch == '0' ? 0 : NotRun).ToArray())
            .ToArray();

    /// <summary>The matrix as table rows in the given order, with a spare column for the abilities and a
    /// spare row for the difficulties.</summary>
    private static List<int?[]> Cells(int[][] results, IReadOnlyList<int> systemOrder, IReadOnlyList<int> taskOrder)
    {
        var rows = new List<int?[]>();
        foreach (int s in systemOrder)
        {
            var row = new int?[taskOrder.Count + 2];
            for (int c = 0; c < taskOrder.Count; c++)
            {
                int x = results[s][taskOrder[c]];
                row[c] = x == NotRun ? null : x;
            }
            rows.Add(row);
        }
        rows.Add(new int?[taskOrder.Count + 2]);
        return rows;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Pass");
        t.Legend("target", "Surprising result");
        t.Legend("frontier", "Stopped at the limit");
        t.Legend("pivot", "Fits badly");
        string[] names = input.GetProperty("systems").EnumerateArray().Select(x => x.GetString()!).ToArray();
        int[][] results = ReadMatrix(input.GetProperty("matrix"));
        int systems = results.Length;
        int tasks = results[0].Length;
        string[] taskNames = Enumerable.Range(0, tasks).Select(k => $"t{k + 1}").ToArray();
        TracedGrid table = t.Grid("results", JsonSerializer.SerializeToElement(new
        {
            values = Cells(results, Enumerable.Range(0, systems).ToArray(), Enumerable.Range(0, tasks).ToArray()),
            row_labels = names.Append("difficulty"),
            col_labels = taskNames.Concat(["passed", "ability"]),
        }));
        var passed = new int[systems];
        var given = new int[systems];
        for (int s = 0; s < systems; s++)
        {
            for (int k = 0; k < tasks; k++)
            {
                if (results[s][k] != NotRun)
                {
                    given[s]++;
                    passed[s] += results[s][k];
                }
            }
            table.SetText(s, tasks, $"{passed[s]}/{given[s]}");
        }
        TracedPlot chart = t.Plot("log likelihood", ["log likelihood"], "epoch", "log likelihood");
        var (ability, difficulty) = Fit(results, table, chart, t);

        // The same matrix, strongest system at the top and easiest task on the left.
        List<int> systemOrder = Descending(ability);
        List<int> taskOrder = Descending(difficulty.Select(d => -d).ToArray());
        List<int?[]> values = Cells(results, systemOrder, taskOrder);
        values.Add(new int?[tasks + 2]);
        TracedGrid ordered = t.Grid("sorted", JsonSerializer.SerializeToElement(new
        {
            values,
            row_labels = systemOrder.Select(s => names[s]).Concat(["difficulty", "misfit"]),
            col_labels = taskOrder.Select(k => taskNames[k]).Concat(["passed", "ability"]),
        }));
        var stopped = new List<string>();
        for (int r = 0; r < systems; r++)
        {
            int s = systemOrder[r];
            ordered.SetText(r, tasks, $"{passed[s]}/{given[s]}");
            ordered.SetReal(r, tasks + 1, Rounded(ability[s]));
            if (ability[s] >= Limit || ability[s] <= -Limit)
            {
                ordered.Mark(r, tasks + 1, "frontier");
                stopped.Add(names[s]);
            }
            for (int c = 0; c < tasks; c++)
            {
                int k = taskOrder[c];
                if (results[s][k] == NotRun)
                {
                    continue;
                }
                double p = Fmath.Sigmoid(ability[s] - difficulty[k]);
                if ((results[s][k] == 1 && p < 1.0 - Surprise) || (results[s][k] == 0 && p > Surprise))
                {
                    ordered.Mark(r, c, "target");
                }
                else if (results[s][k] == 1)
                {
                    ordered.Mark(r, c, "done");
                }
            }
        }
        int worst = -1; // the column of the task that fits worst
        double worstFit = 0.0;
        for (int c = 0; c < tasks; c++)
        {
            int k = taskOrder[c];
            ordered.SetReal(systems, c, Rounded(difficulty[k]));
            if (difficulty[k] >= Limit || difficulty[k] <= -Limit)
            {
                ordered.Mark(systems, c, "frontier");
                stopped.Add(taskNames[k]);
            }
            double fitK = Misfit(results, ability, difficulty, k);
            ordered.SetReal(systems + 1, c, Rounded(fitK));
            if (fitK > worstFit)
            {
                worst = c;
                worstFit = fitK;
            }
        }
        t.Set("log likelihood", Rounded(LogLikelihood(results, ability, difficulty)));
        if (stopped.Count > 0)
        {
            t.Note($"No finite value fits {string.Join(", ", stopped)}: every result there is the same, so the likelihood "
                + $"keeps rising as the estimate runs off, and the fit stops it at the limit of {Decimal(Limit)}");
        }
        if (worstFit > 2.0)
        {
            ordered.Mark(systems + 1, worst, "pivot");
            t.Note($"{taskNames[taskOrder[worst]]} fits badly (misfit {Decimal(worstFit)}): its passes and fails run "
                + "against the order the other tasks agree on, which is what a wrong answer key or a broken grader "
                + "looks like");
        }
        // Two systems with the same raw score that the model ranks furthest apart.
        int first = -1;
        int second = -1;
        double gap = 0.5;
        for (int a = 0; a < systems; a++)
        {
            for (int b = 0; b < systems; b++)
            {
                if (passed[a] == passed[b] && given[a] == given[b] && ability[a] - ability[b] > gap)
                {
                    first = a;
                    second = b;
                    gap = ability[a] - ability[b];
                }
            }
        }
        if (first >= 0)
        {
            t.Note($"{names[first]} and {names[second]} both passed {passed[first]} of {given[first]} tasks, but "
                + $"{names[first]} was given harder ones: ability {Decimal(ability[first])} against "
                + $"{Decimal(ability[second])}");
        }
    }
}
