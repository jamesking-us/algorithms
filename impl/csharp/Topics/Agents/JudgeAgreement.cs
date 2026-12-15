// Calibrating an LLM judge: compare the judge's pass/fail labels with a human's on the same items. Count
// the four combinations in a confusion matrix, then compute raw agreement (the share of items where the two
// agree) and Cohen's kappa, which asks how much of that agreement is more than two labellers with these
// pass rates would reach by chance.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class JudgeAgreement
{
    private const int Human = 0; // the rows of the table of labels
    private const int Judge = 1;
    private const int Pass = 0; // rows and columns of the confusion matrix
    private const int Fail = 1;

    /// <summary>A stand-in for a model judging each item: it gives the human's label, except that it turns
    /// a pass into a fail with probability passToFail percent and a fail into a pass with failToPass
    /// percent.</summary>
    public static List<int> BiasedJudge(IReadOnlyList<int> human, int passToFail, int failToPass, Prng prng)
    {
        var judge = new List<int>();
        foreach (int label in human)
        {
            bool flip = prng.NextInt(100) < (label == 1 ? passToFail : failToPass);
            judge.Add(flip ? 1 - label : label);
        }
        return judge;
    }

    /// <summary>Count the items by (human label, judge label). Rows are the human's label, columns the
    /// judge's.</summary>
    public static int[][] Confusion(TracedGrid labels, TracedGrid matrix)
    {
        int[][] counts = [[0, 0], [0, 0]];
        for (int item = 0; item < labels.Cols; item++)
        {
            int human = labels.Get(Human, item) == 1 ? Pass : Fail;
            int judge = labels.Get(Judge, item) == 1 ? Pass : Fail;
            counts[human][judge]++;
            matrix.Set(human, judge, counts[human][judge]);
        }
        return counts;
    }

    /// <summary>Raw agreement, the agreement expected by chance, and Cohen's kappa. Kappa is 0 when both
    /// labellers always give the same single label, where the formula would divide by zero.</summary>
    public static (double Observed, double Expected, double Kappa) Agreement(int[][] counts)
    {
        int n = counts[0][0] + counts[0][1] + counts[1][0] + counts[1][1];
        int agree = counts[0][0] + counts[1][1];
        int humanPass = counts[0][0] + counts[0][1];
        int judgePass = counts[0][0] + counts[1][0];
        // By chance both say pass with probability (humanPass / n) * (judgePass / n), and likewise for fail.
        int chance = humanPass * judgePass + (n - humanPass) * (n - judgePass); // times n * n
        double observed = (double)agree / n;
        double expected = (double)chance / (n * n);
        if (chance == n * n)
        {
            return (observed, expected, 0.0);
        }
        return (observed, expected, (double)(agree * n - chance) / (n * n - chance));
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Agree");
        t.Legend("rejected", "Disagree");
        var human = input.GetProperty("human").EnumerateArray().Select(x => x.GetInt32()).ToList();
        List<int> judge;
        if (input.TryGetProperty("judge", out JsonElement given))
        {
            judge = given.EnumerateArray().Select(x => x.GetInt32()).ToList();
        }
        else
        {
            judge = BiasedJudge(human, input.GetProperty("pass_to_fail").GetInt32(),
                input.GetProperty("fail_to_pass").GetInt32(), new Prng(input.GetProperty("seed").GetUInt64()));
        }
        int n = human.Count;
        TracedGrid labels = t.Table("labels", ["human", "judge"],
            Enumerable.Range(1, n).Select(i => i.ToString()).ToList());
        for (int item = 0; item < n; item++)
        {
            labels.Set(Human, item, human[item]);
            labels.Set(Judge, item, judge[item]);
            labels.Mark(Judge, item, judge[item] == human[item] ? "done" : "rejected");
        }
        TracedGrid matrix = t.Table("confusion matrix", ["human: pass", "human: fail"], ["judge: pass", "judge: fail"]);
        for (int row = 0; row < 2; row++)
        {
            for (int column = 0; column < 2; column++)
            {
                matrix.Set(row, column, 0);
                matrix.Mark(row, column, row == column ? "done" : "rejected");
            }
        }
        int[][] counts = Confusion(labels, matrix);
        var (observed, expected, kappa) = Agreement(counts);
        t.Set("raw agreement", observed);
        t.Set("agreement by chance", expected);
        t.Set("kappa", kappa);
        int agree = counts[Pass][Pass] + counts[Fail][Fail];
        t.Note($"The judge agrees with the human on {agree} of {n} items. Labellers who pass "
            + $"{counts[Pass][Pass] + counts[Pass][Fail]} and {counts[Pass][Pass] + counts[Fail][Pass]} of {n} "
            + $"would agree on about {(int)(expected * n + 0.5)} by chance alone");
        if (counts[Fail][Pass] > counts[Pass][Fail]
            && counts[Fail][Pass] * 2 >= counts[Fail][Pass] + counts[Fail][Fail])
        {
            t.Note($"The judge is lenient: it passes {counts[Fail][Pass]} of the "
                + $"{counts[Fail][Pass] + counts[Fail][Fail]} items the human failed");
        }
    }
}
