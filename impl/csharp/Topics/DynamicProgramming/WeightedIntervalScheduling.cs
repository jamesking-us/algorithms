// Weighted interval scheduling: the most valuable set of jobs of which no two overlap.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class WeightedIntervalScheduling
{
    private const int From = 0, To = 1, Value = 2, Before = 3, Best = 4; // the columns of the table

    /// <summary>Jobs are named A, B, C, ... in input order.</summary>
    public static string Name(int k) => ((char)('A' + k)).ToString();

    /// <summary>Draw the job in table row <paramref name="row"/> as a bar from its start to its finish, row 1 at the top.</summary>
    private static void Draw(TracedPlane timeline, int[] order, int row, int n, int start, int finish, string? state)
    {
        double y = n + 1 - row;
        timeline.Path(Name(order[row - 1]), [(start, y), (finish, y)], state: state);
    }

    /// <summary>
    /// Return the indices of a set of jobs of greatest total value of which no two overlap.
    /// There is at least one job, and every job finishes after it starts. One may start at the
    /// moment another finishes.
    /// </summary>
    public static List<int> Schedule(int[] starts, int[] finishes, int[] values, Tracer t)
    {
        int n = starts.Length;
        // Earliest finish first; ties stay in input order, because OrderBy is a stable sort.
        int[] order = Enumerable.Range(0, n).OrderBy(k => finishes[k]).ToArray();
        TracedGrid jobs = t.Table("jobs", ["none", .. order.Select(Name)], ["from", "to", "value", "p", "best"]);
        TracedPlane timeline = t.Plane("timeline", JsonSerializer.SerializeToElement(
            new { x_min = 0, x_max = finishes.Max(), y_min = 0, y_max = n + 1, x_label = "time" }));
        for (int row = 1; row <= n; row++)
        {
            int k = order[row - 1];
            jobs.Set(row, From, starts[k]);
            jobs.Set(row, To, finishes[k]);
            jobs.Set(row, Value, values[k]);
            timeline.Add(starts[k], n + 1 - row, Name(k));
            Draw(timeline, order, row, n, starts[k], finishes[k], null);
        }
        jobs.Set(0, Best, 0); // no jobs at all are worth nothing

        for (int j = 1; j <= n; j++)
        {
            int start = jobs.Get(j, From);
            Draw(timeline, order, j, n, start, jobs.Value(j, To), "active");
            timeline.Path("start", [(start, 0.0), (start, n + 1)], state: "pivot");
            // p(j): the last row whose job is over by the time job j starts. The "to" column is sorted.
            int p = 0;
            int lo = 1, hi = j - 1;
            while (lo <= hi)
            {
                int mid = (lo + hi) / 2;
                if (jobs.Get(mid, To) <= start)
                {
                    p = mid;
                    lo = mid + 1;
                }
                else
                {
                    hi = mid - 1;
                }
            }
            jobs.Set(j, Before, p);
            int value = jobs.Get(j, Value);
            int withJ = jobs.Get(p, Best); // job j, then the best of rows 1..p
            int withoutJ = jobs.Get(j - 1, Best); // the best of rows 1..j-1
            jobs.Set(j, Best, Math.Max(value + withJ, withoutJ));
            Draw(timeline, order, j, n, start, jobs.Value(j, To), null);
        }
        timeline.Path("start", []);
        t.Set("best", jobs.Value(n, Best));

        // Walk back from the last row. Take job j if it is worth taking, then jump to p(j).
        var chosen = new List<int>();
        int i = n;
        while (i > 0)
        {
            int p = jobs.Value(i, Before);
            if (jobs.Value(i, Value) + jobs.Value(p, Best) >= jobs.Value(i - 1, Best))
            {
                chosen.Add(order[i - 1]);
                jobs.Mark(i, Best, "path");
                Draw(timeline, order, i, n, jobs.Value(i, From), jobs.Value(i, To), "path");
                for (int k = i - 1; k > p; k--) // rows p+1..i-1 all overlap job i
                {
                    jobs.Mark(k, Best, "rejected");
                    Draw(timeline, order, k, n, jobs.Value(k, From), jobs.Value(k, To), "rejected");
                }
                i = p;
            }
            else
            {
                jobs.Mark(i, Best, "rejected");
                Draw(timeline, order, i, n, jobs.Value(i, From), jobs.Value(i, To), "rejected");
                i--;
            }
        }
        chosen.Reverse();
        return chosen;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Schedule(Integers(input.GetProperty("starts")), Integers(input.GetProperty("finishes")),
            Integers(input.GetProperty("values")), t);

    private static int[] Integers(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();
}
