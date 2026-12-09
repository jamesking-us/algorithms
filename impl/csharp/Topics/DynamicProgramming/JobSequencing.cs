// Job sequencing with deadlines: earn the most by doing the best jobs, each in the latest free slot it allows.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class JobSequencing
{
    private const int Deadline = 0, Profit = 1, Slot = 2; // the columns of the jobs table

    /// <summary>Jobs are named A, B, C, ... in input order.</summary>
    public static string Name(int k) => ((char)('A' + k)).ToString();

    /// <summary>
    /// Each job takes one unit of time and earns its profit if it is done by its deadline.
    /// Return the job done in each time slot 1, 2, ... (by input index), or -1 for an idle slot.
    /// There is at least one job, every deadline is at least 1, and every profit is positive.
    /// </summary>
    public static int[] Sequence(int[] deadlines, int[] profits, Tracer t)
    {
        int n = deadlines.Length;
        // Most profitable first; ties stay in input order, because OrderByDescending is a stable sort.
        int[] order = Enumerable.Range(0, n).OrderByDescending(k => profits[k]).ToArray();
        TracedGrid jobs = t.Table("jobs", order.Select(Name).ToList(), ["deadline", "profit", "slot"]);
        for (int row = 0; row < n; row++)
        {
            jobs.Set(row, Deadline, deadlines[order[row]]);
            jobs.Set(row, Profit, profits[order[row]]);
        }
        int last = deadlines.Max();
        TracedGrid slots = t.Table("slots", ["profit"],
            Enumerable.Range(1, last).Select(s => s.ToString()).ToList()); // an empty slot reads 0

        int[] doneIn = Enumerable.Repeat(-1, last).ToArray();
        int total = 0;
        for (int row = 0; row < n; row++)
        {
            int deadline = jobs.Get(row, Deadline);
            int profit = jobs.Get(row, Profit);
            // The latest free slot by the deadline, which leaves the earlier slots for jobs due sooner.
            int slot = deadline;
            while (slot >= 1 && slots.Get(0, slot - 1) != 0)
            {
                slot--;
            }
            if (slot >= 1)
            {
                slots.Set(0, slot - 1, profit);
                jobs.Set(row, Slot, slot);
                jobs.Mark(row, Profit, "path");
                doneIn[slot - 1] = order[row];
                total += profit;
                t.Set("profit", total);
            }
            else
            {
                jobs.Mark(row, Profit, "rejected"); // every slot up to its deadline is taken
            }
        }
        return doneIn;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Sequence(Integers(input.GetProperty("deadlines")), Integers(input.GetProperty("profits")), t);

    private static int[] Integers(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToArray();
}
