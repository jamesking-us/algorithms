// Activity selection: fit the most activities into one room by always taking the one that finishes first.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class ActivitySelection
{
    private const int Start = 0, Finish = 1; // the columns of the table

    /// <summary>Activities are named A, B, C, ... in input order.</summary>
    public static string Name(int k) => ((char)('A' + k)).ToString();

    /// <summary>
    /// Return the indices of a largest set of activities of which no two overlap.
    /// Every activity finishes after it starts. One may start at the moment another finishes.
    /// </summary>
    public static List<int> SelectActivities(int[] starts, int[] finishes, Tracer t)
    {
        int n = starts.Length;
        // Earliest finish first; ties stay in input order, because OrderBy is a stable sort.
        int[] order = Enumerable.Range(0, n).OrderBy(k => finishes[k]).ToArray();
        TracedGrid table = t.Table("activities", order.Select(Name).ToList(), ["from", "to"]);
        for (int row = 0; row < n; row++)
        {
            table.Set(row, Start, starts[order[row]]);
            table.Set(row, Finish, finishes[order[row]]);
        }

        var chosen = new List<int>();
        int freeFrom = 0; // when the last chosen activity finishes
        for (int row = 0; row < n; row++)
        {
            int start = table.Get(row, Start);
            if (chosen.Count == 0 || start >= freeFrom)
            {
                chosen.Add(order[row]);
                freeFrom = table.Get(row, Finish);
                t.Set("free from", freeFrom);
                table.Mark(row, Start, "path");
                table.Mark(row, Finish, "path");
            }
            else
            {
                table.Mark(row, Start, "rejected"); // it starts before the room is free
                table.Mark(row, Finish, "rejected");
            }
        }
        t.Set("chosen", chosen.Count);
        return chosen;
    }

    public static void Run(JsonElement input, Tracer t) =>
        SelectActivities(Integers(input.GetProperty("starts")), Integers(input.GetProperty("finishes")), t);

    private static int[] Integers(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();
}
