// Agent memory: a store of short records, each with the time it was last used, an importance from 1 to
// 10 and a few keywords. A query scores every record on recency (which decays exponentially with the time
// since the record was last used), importance and relevance, recalls the k best, and marks them as used
// now. When the store is full, the record that scores lowest is evicted. Relevance is the share of the
// query's keywords a record has: a stand-in for the similarity of two embeddings.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class AgentMemory
{
    private const int LastUsed = 0, Recency = 1, Importance = 2, Relevance = 3, Total = 4; // the columns of the table

    /// <summary>100 for a record used just now, falling by a factor of e every `decay` time units.</summary>
    public static int RecencyOf(int age, int decay) => (int)(100.0 * Fmath.Exp(-(double)age / decay) + 0.5);

    /// <summary>A stand-in for embedding similarity: the percentage of the query's keywords the record
    /// has.</summary>
    public static int KeywordOverlap(IReadOnlyList<string> query, IReadOnlyList<string> keywords)
    {
        if (query.Count == 0)
        {
            return 0;
        }
        int shared = 0;
        foreach (string word in query)
        {
            if (keywords.Contains(word))
            {
                shared++;
            }
        }
        return 100 * shared / query.Count;
    }

    public sealed class MemoryStore(TracedGrid table, Tracer t, int[] weights, int decay, int capacity)
    {
        // `weights` are those of recency, importance and relevance.
        private readonly List<int> _lastUsed = [];
        private readonly List<int> _importance = [];
        private readonly List<List<string>> _keywords = [];
        private readonly List<bool> _live = []; // false once a record has been evicted
        private int _count; // live records
        private List<int> _recalled = []; // the records the last query recalled

        public List<string> Texts { get; } = [];

        /// <summary>Fill in the three components of a record's score for this moment and query; return
        /// the total.</summary>
        private int Score(int record, int now, IReadOnlyList<string> query)
        {
            int recent = RecencyOf(now - _lastUsed[record], decay);
            int relevant = KeywordOverlap(query, _keywords[record]);
            int total = weights[0] * recent + weights[1] * 10 * _importance[record] + weights[2] * relevant;
            table.Set(record, Recency, recent);
            table.Set(record, Relevance, relevant);
            table.Set(record, Total, total);
            return total;
        }

        /// <summary>Add a record, first evicting the lowest-scoring one if the store is full. Return the
        /// number of the evicted record, or -1.</summary>
        public int Store(int now, string text, int importance, List<string> keywords)
        {
            ClearMarks();
            int evicted = -1;
            if (_count == capacity)
            {
                int lowest = 0;
                for (int record = 0; record < Texts.Count; record++)
                {
                    if (!_live[record])
                    {
                        continue;
                    }
                    int total = Score(record, now, []); // nothing is being asked: relevance counts for nothing
                    if (evicted < 0 || total < lowest)
                    {
                        evicted = record;
                        lowest = total;
                    }
                }
                _live[evicted] = false;
                _count--;
                for (int column = 0; column <= Total; column++)
                {
                    table.Mark(evicted, column, "rejected");
                }
                t.Note($"The store is full: \"{Texts[evicted]}\" has the lowest score ({lowest}) and is evicted");
            }
            int row = table.AddRow(text);
            Texts.Add(text);
            _lastUsed.Add(now);
            _importance.Add(importance);
            _keywords.Add(keywords);
            _live.Add(true);
            _count++;
            table.Set(row, LastUsed, now);
            table.Set(row, Importance, 10 * importance);
            return evicted;
        }

        /// <summary>Score every record, return the k best (highest total first, the older record on a
        /// tie), and mark them as used now.</summary>
        public List<int> Recall(int now, IReadOnlyList<string> query, int k)
        {
            ClearMarks();
            var totals = new int[Texts.Count];
            for (int record = 0; record < Texts.Count; record++)
            {
                if (_live[record])
                {
                    totals[record] = Score(record, now, query);
                }
            }
            var chosen = new List<int>();
            while (chosen.Count < k && chosen.Count < _count)
            {
                int best = -1;
                for (int record = 0; record < Texts.Count; record++)
                {
                    if (_live[record] && !chosen.Contains(record) && (best < 0 || totals[record] > totals[best]))
                    {
                        best = record;
                    }
                }
                chosen.Add(best);
                table.Mark(best, Total, "done");
            }
            foreach (int record in chosen) // recalling a memory refreshes it
            {
                _lastUsed[record] = now;
                table.Set(record, LastUsed, now);
            }
            _recalled = chosen;
            return chosen;
        }

        private void ClearMarks()
        {
            foreach (int record in _recalled)
            {
                if (_live[record])
                {
                    table.Mark(record, Total, "idle");
                }
            }
            _recalled = [];
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Recalled");
        t.Legend("rejected", "Evicted");
        TracedGrid table = t.Table("memory", [], ["last used", "recency", "importance", "relevance", "total"]);
        int[] weights = input.GetProperty("weights").EnumerateArray().Select(weight => weight.GetInt32()).ToArray();
        var store = new MemoryStore(table, t, weights, input.GetProperty("decay").GetInt32(),
            input.GetProperty("capacity").GetInt32());
        int k = input.GetProperty("k").GetInt32();
        t.Set("weights", $"recency x{weights[0]}, importance x{weights[1]}, relevance x{weights[2]}");
        foreach (JsonElement e in input.GetProperty("events").EnumerateArray())
        {
            int now = e.GetProperty("time").GetInt32();
            List<string> keywords = e.GetProperty("keywords").EnumerateArray().Select(word => word.GetString()!).ToList();
            t.Set("time", now);
            if (e.GetProperty("kind").GetString() == "store")
            {
                store.Store(now, e.GetProperty("text").GetString()!, e.GetProperty("importance").GetInt32(), keywords);
                continue;
            }
            t.Set("query", string.Join(" ", keywords));
            List<int> recalled = store.Recall(now, keywords, k);
            string names = string.Join(", ", recalled.Select(record => $"\"{store.Texts[record]}\""));
            t.Note($"Query \"{e.GetProperty("text").GetString()}\" at time {now} recalls: "
                + (recalled.Count > 0 ? names : "nothing"));
        }
    }
}
