// Apriori: find the sets of items often bought together, one size at a time, and the rules they imply.
//
// The support of an itemset is the number of transactions that contain all of it. Every subset of a frequent
// itemset is frequent too, so the candidates of size k + 1 are built only by joining frequent itemsets of size
// k, and a candidate is dropped without counting if any of its subsets of size k is infrequent. The surviving
// candidates are counted in one pass over the transactions. From each frequent itemset I, a rule A -> I - A
// is reported when its confidence, support(I) / support(A), is high enough.
using System.Text.Json;
using Algoviz;

namespace Topics.MachineLearning;

public static class Apriori
{
    private static string NameOf(List<int> itemset, List<string> items) => string.Join("", itemset.Select(i => items[i]));

    /// <summary>Whether a transaction holds every item of the set; stops at the first item missing.</summary>
    private static bool Contains(TracedGrid transactions, int row, List<int> itemset)
    {
        foreach (int item in itemset)
        {
            if (transactions.Get(row, item) == 0)
            {
                return false;
            }
        }
        return true;
    }

    /// <summary>Join two frequent itemsets of size k that agree on all but their last item into one of size k + 1.</summary>
    private static List<List<int>> CandidatesFrom(List<List<int>> frequent)
    {
        var joined = new List<List<int>>();
        for (int a = 0; a < frequent.Count; a++)
        {
            for (int b = a + 1; b < frequent.Count; b++)
            {
                if (frequent[a].Take(frequent[a].Count - 1).SequenceEqual(frequent[b].Take(frequent[b].Count - 1)))
                {
                    joined.Add([.. frequent[a], frequent[b][^1]]);
                }
            }
        }
        return joined;
    }

    private static int IndexOf(List<List<int>> itemsets, List<int> itemset) =>
        itemsets.FindIndex(s => s.SequenceEqual(itemset));

    /// <summary>The Apriori test: drop one item at a time; every such subset must have been frequent.</summary>
    private static bool HasInfrequentSubset(List<int> candidate, List<List<int>> frequent)
    {
        for (int skip = 0; skip < candidate.Count; skip++)
        {
            List<int> subset = candidate.Where((_, k) => k != skip).ToList();
            if (IndexOf(frequent, subset) < 0)
            {
                return true;
            }
        }
        return false;
    }

    /// <summary>
    /// Find every itemset bought together in at least minSupport transactions, with its support. Bucket k - 1
    /// collects the frequent itemsets of size k; the last bucket collects the rejected candidates.
    /// </summary>
    public static (List<List<int>> Found, List<int> Supports) FrequentItemsets(
        TracedGrid transactions, TracedBuckets itemsets, Tracer t, List<string> items, int minSupport)
    {
        int rejected = itemsets.Count - 1;
        int key = 0; // every candidate gets its own key; the bucket shows its label instead
        var found = new List<List<int>>();
        var supports = new List<int>();
        List<List<int>> candidates = Enumerable.Range(0, items.Count).Select(i => new List<int> { i }).ToList();
        var previous = new List<List<int>>(); // the frequent itemsets one item smaller than the candidates
        int size = 1;
        while (candidates.Count > 0)
        {
            t.Set("size", size);
            var frequent = new List<List<int>>();
            foreach (List<int> candidate in candidates)
            {
                string label = NameOf(candidate, items);
                if (size > 1 && HasInfrequentSubset(candidate, previous))
                {
                    itemsets.Put(rejected, key, label: label); // never counted
                    key++;
                    continue;
                }
                int bucket = size - 1;
                itemsets.Put(bucket, key, 0, label: label);
                int slot = itemsets.Size(bucket) - 1;
                int support = 0;
                for (int row = 0; row < transactions.Rows; row++)
                {
                    if (Contains(transactions, row, candidate))
                    {
                        support++;
                        itemsets.SetValue(bucket, slot, support);
                    }
                }
                if (support >= minSupport)
                {
                    frequent.Add(candidate);
                    supports.Add(support);
                }
                else
                {
                    itemsets.Remove(bucket, slot);
                    itemsets.Put(rejected, key, support, label: label);
                }
                key++;
            }
            found.AddRange(frequent);
            previous = frequent;
            size++;
            if (size > rejected)
            {
                break; // no transaction is longer than this: no bigger itemset can be frequent
            }
            candidates = CandidatesFrom(frequent);
        }
        return (found, supports);
    }

    /// <summary>Every rule A -> B with A and B disjoint, A + B frequent and confidence (in whole percent) high enough.</summary>
    public static List<(List<int> Given, List<int> Then, int Confidence)> Rules(
        List<List<int>> found, List<int> supports, List<string> items, int minConfidence, TracedBuckets board)
    {
        var rules = new List<(List<int> Given, List<int> Then, int Confidence)>();
        for (int f = 0; f < found.Count; f++)
        {
            List<int> itemset = found[f];
            if (itemset.Count < 2)
            {
                continue;
            }
            for (int mask = 1; mask < (1 << itemset.Count) - 1; mask++)
            {
                List<int> given = itemset.Where((_, i) => (mask & (1 << i)) != 0).ToList();
                List<int> then = itemset.Where((_, i) => (mask & (1 << i)) == 0).ToList();
                int confidence = supports[f] * 100 / supports[IndexOf(found, given)];
                if (confidence >= minConfidence)
                {
                    board.Put(0, rules.Count, confidence, label: NameOf(given, items) + "->" + NameOf(then, items));
                    rules.Add((given, then, confidence));
                }
            }
        }
        return rules;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        List<string> items = input.GetProperty("items").EnumerateArray().Select(i => i.GetString()!).ToList();
        List<List<string>> baskets = input.GetProperty("transactions").EnumerateArray()
            .Select(b => b.EnumerateArray().Select(i => i.GetString()!).ToList()).ToList();
        var values = baskets.Select(basket => items.Select(item => basket.Contains(item) ? (int?)1 : null).ToArray()).ToArray();
        TracedGrid transactions = t.Grid("transactions", JsonSerializer.SerializeToElement(new
        {
            values,
            row_labels = Enumerable.Range(1, baskets.Count).Select(r => $"T{r}").ToArray(),
            col_labels = items,
        }));
        int longest = Math.Max(1, baskets.Max(b => b.Count));
        var labels = Enumerable.Range(1, longest).Select(k => $"size {k}").Append("rejected").ToList();
        TracedBuckets itemsets = t.Buckets("itemsets", labels.Count, labels);
        TracedBuckets board = t.Buckets("rules", 1, ["confidence %"]);
        int minSupport = input.GetProperty("min_support").GetInt32();
        t.Set("min support", minSupport);
        (List<List<int>> found, List<int> supports) = FrequentItemsets(transactions, itemsets, t, items, minSupport);
        int minConfidence = input.GetProperty("min_confidence").GetInt32();
        t.Set("min confidence %", minConfidence);
        Rules(found, supports, items, minConfidence, board);
    }
}
