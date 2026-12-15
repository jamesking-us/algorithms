// Parallelization, two ways. Voting: ask the same question several times and keep the most common
// answer, which helps exactly when the right answer is more likely than any single wrong one. Sectioning:
// split a job into independent parts, give each to its own worker, and join the results. The model is a
// stand-in: a noisy answerer that is right with a fixed probability, drawn from the shared generator.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class SelfConsistencyVoting
{
    /// <summary>The stand-in for one model call: the right answer truth p times in 100, otherwise one of the
    /// other answers, chosen in proportion to weights (one weight per wrong answer, in order).</summary>
    public static int NoisyAnswer(Prng prng, int truth, int p, IReadOnlyList<int> weights)
    {
        if (prng.NextInt(100) < p)
        {
            return truth;
        }
        int total = 0;
        foreach (int weight in weights)
        {
            total += weight;
        }
        int pick = prng.NextInt(total);
        int k = 0;
        while (pick >= weights[k])
        {
            pick -= weights[k];
            k++;
        }
        return k < truth ? k : k + 1; // the k-th answer that is not the right one
    }

    /// <summary>The answer given most often. Among equals, the one that was given first.</summary>
    public static int Plurality(IReadOnlyList<int> answers, int options)
    {
        int[] count = new int[options];
        foreach (int answer in answers)
        {
            count[answer]++;
        }
        int best = 0;
        foreach (int c in count)
        {
            best = Math.Max(best, c);
        }
        foreach (int answer in answers)
        {
            if (count[answer] == best)
            {
                return answer;
            }
        }
        return -1; // no answers at all
    }

    /// <summary>Ask the question n times, tally the answers as they arrive, and return the winner.</summary>
    public static int Vote(TracedArray tally, TracedList samples, Prng prng, int n, int truth, int p, IReadOnlyList<int> weights)
    {
        tally.Mark(truth, "target");
        var answers = new List<int>();
        for (int i = 0; i < n; i++)
        {
            int answer = NoisyAnswer(prng, truth, p, weights);
            answers.Add(answer);
            samples.Append(answer);
            tally.Set(answer, tally.Peek(answer) + 1);
        }
        int winner = Plurality(answers, tally.Length);
        tally.Mark(winner, winner == truth ? "done" : "rejected");
        return winner;
    }

    /// <summary>How many of trials separate votes of n answers each come out right.</summary>
    public static int Measure(Prng prng, int n, int trials, int options, int truth, int p, IReadOnlyList<int> weights)
    {
        int right = 0;
        int[] answers = new int[n];
        for (int trial = 0; trial < trials; trial++)
        {
            for (int i = 0; i < n; i++)
            {
                answers[i] = NoisyAnswer(prng, truth, p, weights);
            }
            if (Plurality(answers, options) == truth)
            {
                right++;
            }
        }
        return right;
    }

    /// <summary>Measure the vote's accuracy for every p in ps and every number of votes in sizes, and chart it
    /// in percent. Return the counts of right outcomes, by p and then by size.</summary>
    public static List<List<int>> AccuracyChart(TracedPlot chart, Prng prng, IReadOnlyList<int> sizes, int trials, int options,
        int truth, IReadOnlyList<int> ps, IReadOnlyList<int> weights)
    {
        var counts = new List<List<int>>();
        foreach (int p in ps)
        {
            var row = new List<int>();
            foreach (int n in sizes)
            {
                int right = Measure(prng, n, trials, options, truth, p, weights);
                chart.Add($"p = {p}%", n, 100.0 * right / trials);
                row.Add(right);
            }
            counts.Add(row);
        }
        return counts;
    }

    /// <summary>Sectioning: cut the job into as many runs of neighbouring items as there are result slots, let
    /// one worker total each run, and join the totals. A worker's time is the size of its part. Return the
    /// joined total and the time taken when the workers run side by side.</summary>
    public static (int Total, int Longest) Section(TracedArray job, TracedArray results, Tracer t)
    {
        int n = job.Length;
        int workers = results.Length;
        int longest = 0;
        for (int w = 0; w < workers; w++)
        {
            int lo = w * n / workers;
            int hi = (w + 1) * n / workers - 1;
            job.Range("part", lo, hi);
            int subtotal = 0;
            for (int i = lo; i <= hi; i++)
            {
                subtotal += job.Get(i);
            }
            results.Set(w, subtotal);
            longest = Math.Max(longest, subtotal);
        }
        job.Range("part", 0, -1);
        int total = 0;
        for (int w = 0; w < workers; w++) // the join
        {
            total += results.Get(w);
        }
        t.Set("joined result", total);
        t.Set("time in parallel", longest);
        return (total, longest);
    }

    private static List<int> Ints(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToList();

    public static void Run(JsonElement input, Tracer t)
    {
        if (input.TryGetProperty("items", out JsonElement items))
        {
            int workers = input.GetProperty("workers").GetInt32();
            TracedArray job = t.Array("job", items);
            TracedArray results = t.Array("results", new int[workers]);
            (int total, int longest) = Section(job, results, t);
            t.Note($"One worker doing every part in turn would take {total} units of time; {workers} side by side take as long as the largest part, {longest}");
            return;
        }
        t.Legend("target", "Right answer");
        t.Legend("done", "Winner, right");
        t.Legend("rejected", "Winner, wrong");
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int options = input.GetProperty("options").GetInt32();
        int truth = input.GetProperty("truth").GetInt32();
        int wanted = input.GetProperty("samples").GetInt32();
        int trials = input.GetProperty("trials").GetInt32();
        List<int> ps = Ints(input.GetProperty("p"));
        List<int> weights = Ints(input.GetProperty("weights"));
        TracedArray tally = t.Array("tally", new int[options]);
        TracedList samples = t.List("answers");
        int winner = Vote(tally, samples, prng, wanted, truth, ps[0], weights);
        t.Note($"Answer {truth} is the right one, and {tally.Peek(truth)} of the {wanted} answers gave it: the vote picks answer {winner}, which is {(winner == truth ? "right" : "wrong")}");
        TracedPlot chart = t.Plot("accuracy", ps.Select(p => $"p = {p}%"), "answers per vote", "votes that are right, %");
        t.Note($"Now measure: for each size of vote, {trials} separate votes, for each chance p of a single right answer");
        AccuracyChart(chart, prng, Ints(input.GetProperty("sizes")), trials, options, truth, ps, weights);
    }
}
