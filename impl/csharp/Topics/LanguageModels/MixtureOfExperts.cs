// Mixture-of-experts routing: a layer holds several expert networks, and a small gate scores every
// expert for every token. Each token is sent only to its two best experts, whose gate weights are
// renormalised to add up to 1. If the gate favours one expert that expert does almost all the work;
// a capacity limit sends the overflow to each token's next choice and evens the load.
//
// The gate scores are given in the input and the experts themselves are not run: the routing is the
// real mechanism, the numbers are made up.
using System.Text.Json;
using Algoviz;

namespace Topics.LanguageModels;

public static class MixtureOfExperts
{
    public const int Top = 2; // experts per token

    /// <summary>The experts from highest gate score to lowest; equal scores keep their order.</summary>
    public static List<int> Ranking(double[] scores)
    {
        var order = new List<int>();
        for (int e = 0; e < scores.Length; e++)
        {
            int at = order.Count;
            while (at > 0 && scores[order[at - 1]] < scores[e])
            {
                at--;
            }
            order.Insert(at, e);
        }
        return order;
    }

    /// <summary>A softmax over the chosen experts only, in whole percent that add up to 100.</summary>
    public static int[] WeightsOf(double[] scores, List<int> chosen)
    {
        if (chosen.Count == 0)
        {
            return [];
        }
        double[] raised = chosen.Select(e => Fmath.Exp(scores[e] - scores[chosen[0]])).ToArray();
        double total = 0.0;
        foreach (double value in raised)
        {
            total += value;
        }
        int[] percent = raised.Select(value => (int)Math.Floor(value / total * 100.0 + 0.5)).ToArray();
        percent[0] += 100 - percent.Sum(); // rounding may leave the sum one off: the best expert absorbs it
        return percent;
    }

    /// <summary>Send each token, in order, to its best experts that still have room. Returns each token's experts.</summary>
    public static List<List<int>> Route(TracedGrid gate, IReadOnlyList<string> names, int capacity,
        TracedGrid weights, TracedArray load, Tracer t)
    {
        int tokens = gate.Rows;
        int experts = gate.Cols;
        int[] counts = new int[experts];
        var routes = new List<List<int>>();
        int moved = 0;
        int dropped = 0;
        for (int i = 0; i < tokens; i++)
        {
            t.Set("token", names[i]);
            double[] scores = Enumerable.Range(0, experts).Select(e => gate.RealValue(i, e)).ToArray();
            var chosen = new List<int>();
            bool overflowed = false;
            foreach (int e in Ranking(scores))
            {
                if (chosen.Count == Top)
                {
                    break;
                }
                if (capacity > 0 && counts[e] == capacity)
                {
                    gate.Mark(i, e, "rejected"); // this expert is full: fall through to the next choice
                    overflowed = true;
                    continue;
                }
                chosen.Add(e);
                gate.Mark(i, e, overflowed ? "frontier" : "done");
                counts[e]++;
                load.Set(e, counts[e]);
            }
            if (overflowed)
            {
                moved++;
                t.Set("tokens moved to a later choice", moved);
            }
            if (chosen.Count < Top)
            {
                dropped += Top - chosen.Count;
                t.Set("places left unfilled", dropped);
            }
            int[] percent = WeightsOf(scores, chosen);
            for (int k = 0; k < chosen.Count; k++)
            {
                weights.Set(i, chosen[k], percent[k]);
            }
            routes.Add(chosen);
        }
        return routes;
    }

    private static List<string> Labels(JsonElement gate, string key) =>
        gate.GetProperty(key).EnumerateArray().Select(label => label.GetString()!).ToList();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "One of the token's two best experts");
        t.Legend("rejected", "Expert full");
        t.Legend("frontier", "A later choice, taken after an overflow");
        t.Legend("pivot", "Busiest expert");
        TracedGrid gate = t.Grid("gate scores", input.GetProperty("gate"));
        List<string> tokens = Labels(input.GetProperty("gate"), "row_labels");
        List<string> experts = Labels(input.GetProperty("gate"), "col_labels");
        TracedGrid weights = t.Table("weights in percent", tokens, experts);
        TracedArray load = t.Array("tokens per expert", new int[experts.Count]);
        int capacity = input.GetProperty("capacity").GetInt32();
        if (capacity > 0)
        {
            t.Set("capacity per expert", capacity);
        }
        List<List<int>> routes = Route(gate, tokens, capacity, weights, load, t);
        int busiest = 0;
        for (int e = 0; e < experts.Count; e++)
        {
            if (load.Peek(e) > load.Peek(busiest))
            {
                busiest = e;
            }
        }
        int slots = routes.Sum(chosen => chosen.Count);
        if (load.Peek(busiest) * experts.Count > slots)
        {
            load.Mark(busiest, "pivot");
        }
        string more = slots % experts.Count == 0 ? "" : $" or {slots / experts.Count + 1}";
        t.Note($"{experts[busiest]} handles {load.Peek(busiest)} of the {slots} token-expert pairs; "
            + $"an even split would give each expert {slots / experts.Count}{more}");
    }
}
