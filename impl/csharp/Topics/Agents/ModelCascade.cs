// Model routing by cascade: every request goes to a cheap model first, which answers and says how
// confident it is. If the confidence is below a threshold the request escalates to a costly model, and its
// answer is used instead. Sweeping the threshold trades cost against accuracy, and how good the trade is
// depends on whether the cheap model's confidence can be trusted.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class ModelCascade
{
    private const int Difficulty = 0; // the rows of the table of requests
    private const int Confidence = 1;
    private const int CheapRight = 2;
    private const int CostlyRight = 3;
    private const int EscalatedColumn = 0; // the columns of the sweep
    private const int CostColumn = 1;
    private const int CorrectColumn = 2;

    /// <summary>Stand-ins for the two models. The cheap one is right with probability (100 - difficulty)
    /// percent; its confidence is 100 - difficulty give or take 10 if it is trustworthy, or a high number
    /// that has nothing to do with the difficulty if it is overconfident. The costly one is right
    /// costlyAccuracy percent of the time whatever the difficulty.</summary>
    public static void StandInModels(IReadOnlyList<int> difficulties, bool overconfident, int costlyAccuracy,
        Prng prng, TracedGrid requests)
    {
        for (int r = 0; r < difficulties.Count; r++)
        {
            int difficulty = difficulties[r];
            bool cheapRight = prng.NextInt(100) >= difficulty;
            int noise = prng.NextInt(21);
            int confidence = overconfident ? 75 + noise : 100 - difficulty + noise - 10;
            confidence = Math.Max(0, Math.Min(99, confidence));
            bool costlyRight = prng.NextInt(100) < costlyAccuracy;
            requests.Set(Difficulty, r, difficulty);
            requests.Set(Confidence, r, confidence);
            requests.Set(CheapRight, r, cheapRight ? 1 : 0);
            requests.Set(CostlyRight, r, costlyRight ? 1 : 0);
        }
    }

    /// <summary>Route every request at one threshold. Return how many escalated, the total cost and the
    /// number of correct answers.</summary>
    public static (int Escalated, int Cost, int Correct) Cascade(TracedGrid requests, int threshold, int cheapCost,
        int costlyCost)
    {
        int escalated = 0;
        int cost = 0;
        int correct = 0;
        for (int r = 0; r < requests.Cols; r++)
        {
            cost += cheapCost; // the cheap model always runs
            if (requests.Value(Confidence, r) < threshold)
            {
                escalated++;
                cost += costlyCost;
                correct += requests.Value(CostlyRight, r);
                requests.Mark(Confidence, r, "frontier");
            }
            else
            {
                correct += requests.Value(CheapRight, r);
            }
        }
        return (escalated, cost, correct);
    }

    /// <summary>Run the cascade at each threshold in turn, lowest first, and chart cost against
    /// accuracy.</summary>
    public static List<(int Escalated, int Cost, int Correct)> Sweep(TracedGrid requests,
        IReadOnlyList<int> thresholds, int cheapCost, int costlyCost, TracedGrid table, TracedPlot chart, Tracer t)
    {
        var results = new List<(int Escalated, int Cost, int Correct)>();
        int n = requests.Cols;
        foreach (int threshold in thresholds)
        {
            t.Set("threshold", threshold);
            var result = Cascade(requests, threshold, cheapCost, costlyCost);
            int row = table.AddRow($"below {threshold}");
            table.Set(row, EscalatedColumn, result.Escalated);
            table.Set(row, CostColumn, result.Cost);
            table.Set(row, CorrectColumn, result.Correct);
            chart.Add("cascade", result.Cost, (double)result.Correct / n);
            results.Add(result);
        }
        return results;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Escalated");
        t.Legend("done", "Chosen threshold");
        var difficulties = input.GetProperty("difficulties").EnumerateArray().Select(x => x.GetInt32()).ToList();
        var thresholds = input.GetProperty("thresholds").EnumerateArray().Select(x => x.GetInt32()).ToList();
        int n = difficulties.Count;
        TracedGrid requests = t.Table("requests", ["difficulty", "confidence", "cheap right", "costly right"],
            Enumerable.Range(1, n).Select(r => r.ToString()).ToList());
        StandInModels(difficulties, input.GetProperty("overconfident").GetBoolean(),
            input.GetProperty("costly_accuracy").GetInt32(), new Prng(input.GetProperty("seed").GetUInt64()), requests);
        TracedGrid table = t.Table("sweep", [], ["escalated", "cost", "correct"]);
        TracedPlot chart = t.Plot("cost against accuracy", ["cascade", "straight line"], "total cost (cents)",
            "share correct");
        var results = Sweep(requests, thresholds, input.GetProperty("cheap_cost").GetInt32(),
            input.GetProperty("costly_cost").GetInt32(), table, chart, t);
        // The straight line between the two ends is what escalating requests at random would give.
        var first = results[0];
        var last = results[^1];
        chart.Add("straight line", first.Cost, (double)first.Correct / n);
        chart.Add("straight line", last.Cost, (double)last.Correct / n);
        int best = 0; // the cheapest threshold whose accuracy is within one answer of the best
        int most = 0;
        foreach (var result in results)
        {
            most = Math.Max(most, result.Correct);
        }
        while (results[best].Correct < most - 1)
        {
            best++;
        }
        table.Mark(best, CorrectColumn, "done");
        if (best == results.Count - 1)
        {
            t.Note($"Escalating everything costs {last.Cost} cents for {last.Correct} of {n} correct. No lower "
                + "threshold comes within one answer of that: this confidence does not pick out the requests "
                + "that need the costly model");
        }
        else
        {
            t.Note($"Escalating everything costs {last.Cost} cents for {last.Correct} of {n} correct. Escalating "
                + $"only below {thresholds[best]} costs {results[best].Cost} cents for {results[best].Correct} correct");
        }
    }
}
