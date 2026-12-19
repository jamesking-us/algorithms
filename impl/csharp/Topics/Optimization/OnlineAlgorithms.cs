// Online algorithms decide without seeing the future, and are judged by their competitive ratio: how much
// worse they can do than the best decision made in hindsight. Ski rental (rent until the rent paid would reach
// the price, then buy), the secretary problem (watch the first n/e candidates, then take the first better one)
// and paging (least recently used against Belady's offline optimum).
using System.Text.Json;
using Algoviz;

namespace Topics.Optimization;

public static class OnlineAlgorithms
{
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

    // -- Ski rental -----------------------------------------------------------------------------------

    /// <summary>What renting at 1 a day and buying on the day the rent would reach the price costs over a season.</summary>
    public static int BreakEvenCost(int days, int price) => days < price ? days : price - 1 + price;

    private static void SkiRental(JsonElement input, Tracer t)
    {
        int price = input.GetProperty("price").GetInt32();
        int days = input.GetProperty("days").GetInt32();
        t.Set("price", price);
        TracedPlot chart = t.Plot("cost", ["rent, then buy", "best in hindsight"], "day", "cost so far",
            steps: ["rent, then buy", "best in hindsight"]);
        t.Note($"Skis cost {price} to buy or 1 a day to rent, and nobody knows how long the season will last. " +
               "Rent until the rent paid plus one more day would reach the price, then buy");
        int paid = 0;
        bool owned = false;
        for (int day = 1; day <= days; day++)
        {
            t.Set("day", day);
            if (!owned)
            {
                if (paid + 1 < price)
                {
                    paid += 1;
                    t.Set("decision", "rent");
                }
                else
                {
                    paid += price;
                    owned = true;
                    t.Set("decision", "buy");
                    t.Note($"Day {day}: {day - 1} days of rent plus one more would reach the price, so buy");
                }
            }
            chart.Add("rent, then buy", day, paid);
            chart.Add("best in hindsight", day, Math.Min(day, price));
        }
        int best = Math.Min(days, price);
        t.Note($"The season lasted {days} days. Knowing that, the best choice costs {best}; the rule paid {paid}, " +
               $"{Decimal((double)paid / best)} times as much");
        // The same rule against every season the future might bring.
        TracedPlot ratios = t.Plot("ratio", ["rent, then buy", "buy on day 1", "always rent"], "season length (days)",
            "cost / best in hindsight", logY: true);
        ratios.Reference("twice the best", 2);
        for (int length = 1; length <= 3 * price; length++)
        {
            int hindsight = Math.Min(length, price);
            ratios.Add("rent, then buy", length, (double)BreakEvenCost(length, price) / hindsight);
            ratios.Add("buy on day 1", length, (double)price / hindsight);
            ratios.Add("always rent", length, (double)length / hindsight);
        }
        t.Note($"Whatever the season, the rule pays at most {Decimal((double)(2 * price - 1) / price)} times the best: it is " +
               $"2-competitive. Buying at once can pay {price} times the best, and renting has no limit at all");
    }

    // -- The secretary problem ------------------------------------------------------------------------

    /// <summary>
    /// Watch the first `skip` candidates without hiring, then hire the first who beats them all (or the last).
    /// Returns the position hired.
    /// </summary>
    public static int Hire(IReadOnlyList<int> scores, int skip)
    {
        int bestSeen = 0;
        for (int i = 0; i < skip; i++)
        {
            bestSeen = Math.Max(bestSeen, scores[i]);
        }
        for (int i = skip; i < scores.Count; i++)
        {
            if (scores[i] > bestSeen)
            {
                return i;
            }
        }
        return scores.Count - 1;
    }

    private static void Secretary(JsonElement input, Tracer t)
    {
        int n = input.GetProperty("n").GetInt32();
        int trials = input.GetProperty("trials").GetInt32();
        var prng = new Prng(input.GetProperty("seed").GetUInt64());
        int skip = (int)(n * Fmath.Exp(-1.0)); // n / e, rounded down
        int[] order = Enumerable.Range(1, n).ToArray(); // scores: n is the best candidate
        prng.Shuffle(order);
        TracedArray candidates = t.Array("candidates", order);
        t.Set("skip", skip);
        t.Note($"{n} candidates arrive one at a time, and each must be hired or turned away on the spot. " +
               $"Watch the first {skip} (n / e) without hiring, then hire the first who beats all of them");
        candidates.Range("watched", 0, skip - 1);
        int bestSeen = 0;
        int bestAt = -1;
        for (int i = 0; i < skip; i++)
        {
            candidates.Pointer("now", i);
            int score = candidates.Get(i);
            if (score > bestSeen)
            {
                bestSeen = score;
                bestAt = i;
            }
        }
        candidates.Pointer("now", -1);
        if (bestAt >= 0)
        {
            candidates.Mark(bestAt, "pivot");
            t.Set("best watched", bestSeen);
        }
        int hired = n - 1;
        for (int i = skip; i < n; i++)
        {
            candidates.Pointer("now", i);
            int score = candidates.Get(i);
            if (score > bestSeen)
            {
                hired = i;
                break;
            }
            candidates.Mark(i, "rejected");
        }
        candidates.Pointer("now", -1);
        candidates.Mark(hired, "target");
        int top = Array.IndexOf(order, n);
        if (hired == top)
        {
            t.Note($"Hired the candidate at position {hired + 1}, the best of all {n}");
        }
        else
        {
            candidates.Mark(top, "path");
            t.Note($"Hired the candidate at position {hired + 1}, scoring {order[hired]}; the best, {n}, was at position {top + 1}");
        }
        // Monte Carlo: how often each rule hires the very best, over many random orders.
        TracedPlot chart = t.Plot("chance of hiring the best", ["observed"], "candidates watched first", "fraction of trials",
            yMin: 0, yMax: 1);
        chart.Reference("1/e", Fmath.Exp(-1.0));
        int bestWins = 0;
        int bestSkip = 0;
        for (int watched = 0; watched < n; watched++)
        {
            int wins = 0;
            for (int trial = 0; trial < trials; trial++)
            {
                prng.Shuffle(order);
                if (order[Hire(order, watched)] == n)
                {
                    wins++;
                }
            }
            chart.Add("observed", watched, (double)wins / trials);
            if (wins > bestWins)
            {
                bestWins = wins;
                bestSkip = watched;
            }
        }
        t.Note($"Over {trials} random orders for each rule, watching {bestSkip} first did best, hiring the very best " +
               $"candidate in {bestWins} of {trials}. As n grows the best rule watches n / e and wins with " +
               "probability 1/e, whatever the scores");
    }

    // -- Paging ---------------------------------------------------------------------------------------

    /// <summary>Requests chosen by someone who watches LRU's frames and always asks for a page it does not hold.</summary>
    public static string AdversaryRequests(int pages, int frames, int count)
    {
        var held = new List<int>(); // LRU order: least recently used first
        string requests = "";
        for (int k = 0; k < count; k++)
        {
            int page = Enumerable.Range(0, pages).First(p => !held.Contains(p));
            requests += (char)('A' + page);
            if (held.Count == frames)
            {
                held.RemoveAt(0);
            }
            held.Add(page);
        }
        return requests;
    }

    /// <summary>The next position after `now` at which the page is requested, or the length of the list if never.</summary>
    private static int NextUse(string requests, int now, string page)
    {
        for (int i = now + 1; i < requests.Length; i++)
        {
            if (requests[i] == page[0])
            {
                return i;
            }
        }
        return requests.Length;
    }

    /// <summary>An empty frame if there is one; otherwise LRU's or Belady's choice of page to evict.</summary>
    private static int ChooseVictim(string[] held, int[] lastUsed, string requests, int now, int policy)
    {
        for (int f = 0; f < held.Length; f++)
        {
            if (held[f] == "")
            {
                return f;
            }
        }
        int victim = 0;
        for (int f = 1; f < held.Length; f++)
        {
            if (policy == 0)
            {
                if (lastUsed[f] < lastUsed[victim])
                {
                    victim = f;
                }
            }
            else if (NextUse(requests, now, held[f]) > NextUse(requests, now, held[victim]))
            {
                victim = f;
            }
        }
        return victim;
    }

    private static void Paging(JsonElement input, Tracer t)
    {
        int frames = input.GetProperty("frames").GetInt32();
        bool given = input.TryGetProperty("requests", out JsonElement listed);
        string requests = given ? listed.GetString()! : AdversaryRequests(frames + 1, frames, input.GetProperty("adversary").GetInt32());
        TracedText text = t.Text("requests", requests);
        TracedGrid table = t.Table("frames", ["LRU", "Belady"], Enumerable.Range(1, frames).Select(f => $"frame {f}").ToList());
        TracedPlot chart = t.Plot("faults", ["LRU", "Belady"], "request", "faults so far", steps: ["LRU", "Belady"]);
        string[][] held = [Enumerable.Repeat("", frames).ToArray(), Enumerable.Repeat("", frames).ToArray()]; // per policy
        int[] lastUsed = new int[frames]; // for LRU
        int[] faults = [0, 0];
        int[] loaded = [-1, -1]; // the frame each policy loaded last, to unmark it
        if (given)
        {
            t.Note("LRU evicts the page used longest ago. Belady evicts the page needed furthest in the future, " +
                   "which only an offline policy can know");
        }
        else
        {
            t.Note($"The requests come from an adversary who watches LRU and always asks for the one page of {frames + 1} " +
                   "it does not hold. Belady sees the whole list in advance");
        }
        for (int now = 0; now < requests.Length; now++)
        {
            text.Pointer("now", now);
            string page = text.Get(now).ToString();
            for (int policy = 0; policy < 2; policy++)
            {
                int frame = -1;
                for (int f = 0; f < frames; f++)
                {
                    if (held[policy][f] == page)
                    {
                        frame = f;
                    }
                }
                if (frame == -1)
                {
                    faults[policy]++;
                    frame = ChooseVictim(held[policy], lastUsed, requests, now, policy);
                    if (loaded[policy] >= 0)
                    {
                        table.Mark(policy, loaded[policy], "idle");
                    }
                    held[policy][frame] = page;
                    table.SetText(policy, frame, page);
                    table.Mark(policy, frame, "target");
                    loaded[policy] = frame;
                }
                if (policy == 0)
                {
                    lastUsed[frame] = now + 1;
                }
            }
            chart.Add("LRU", now + 1, faults[0]);
            chart.Add("Belady", now + 1, faults[1]);
        }
        text.Pointer("now", -1);
        t.Set("LRU faults", faults[0]);
        t.Set("Belady faults", faults[1]);
        t.Note($"LRU faulted {faults[0]} times and Belady {faults[1]}. With {frames} frames no online policy can promise " +
               $"better than {frames} times Belady's count, and LRU keeps within that");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        string problem = input.GetProperty("problem").GetString()!;
        if (problem == "ski rental")
        {
            SkiRental(input, t);
        }
        else if (problem == "secretary")
        {
            t.Legend("pivot", "Best watched");
            t.Legend("target", "Hired");
            t.Legend("rejected", "Turned away");
            t.Legend("path", "Best of all");
            Secretary(input, t);
        }
        else
        {
            t.Legend("target", "Just loaded");
            Paging(input, t);
        }
    }
}
