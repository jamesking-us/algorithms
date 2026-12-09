// Lamport's bakery algorithm: mutual exclusion for n threads from plain reads and writes. A thread
// takes a number one larger than any it can see, then waits until every thread with a smaller
// (number, thread) pair is done. The `choosing` flag makes a thread wait for anyone still picking
// a number. A seeded scheduler interleaves the threads one atomic step at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class BakeryAlgorithm
{
    private const int Choosing = 0, Number = 1; // columns of the shared table

    /// <summary>Where each thread is in its loop.</summary>
    private enum At { Outside, Reading, Taking, Chosen, WaitChoosing, WaitNumber, Inside, Done }

    private const int MaxSteps = 400; // the scheduler stops here even if some thread has not finished

    /// <summary>The next thread from j on that is not thread i itself.</summary>
    private static int After(int i, int j) => j == i ? j + 1 : j;

    /// <summary>Does thread j, holding <paramref name="other"/>, go before thread i, holding
    /// <paramref name="mine"/>? Lower numbers go first, and equal numbers are ordered by thread.</summary>
    private static bool GoesFirst(int other, int j, int mine, int i) => other != 0 && (other < mine || (other == mine && j < i));

    /// <summary>Run n threads that each enter the critical section <paramref name="rounds"/> times.
    /// Return the most threads that were ever inside it at once.</summary>
    public static int Simulate(int n, int rounds, ulong seed, bool useChoosing, Tracer t)
    {
        var names = Enumerable.Range(0, n).Select(i => $"T{i}").ToList();
        TracedGrid shared = t.Table("shared", names, ["choosing", "number"]);
        TracedPlot chart = t.Plot("critical section", ["threads inside"], "step", "threads");
        for (int i = 0; i < n; i++)
        {
            shared.Set(i, Choosing, 0);
            shared.Set(i, Number, 0);
        }
        var prng = new Prng(seed);
        var at = new At[n];
        int[] j = new int[n]; // the thread each one is reading or waiting for
        int[] largest = new int[n]; // the largest number each has seen while choosing
        int[] entered = new int[n];
        int inside = 0;
        int most = 0;
        int running = -1;
        chart.Add("threads inside", 0, 0);
        for (int step = 1; step <= MaxSteps; step++)
        {
            var ready = Enumerable.Range(0, n).Where(k => at[k] != At.Done).ToList();
            if (ready.Count == 0)
            {
                break;
            }
            int i = ready[prng.NextInt(ready.Count)];
            if (i != running)
            {
                running = i;
                t.Set("running", names[i]);
            }

            switch (at[i])
            {
                case At.Outside: // the doorway: announce, then look at every number
                    MarkRow(shared, i, "active");
                    if (useChoosing)
                    {
                        shared.Set(i, Choosing, 1);
                    }
                    largest[i] = 0;
                    j[i] = After(i, 0);
                    at[i] = At.Reading;
                    break;
                case At.Reading:
                    int seen = shared.Get(j[i], Number);
                    largest[i] = Math.Max(largest[i], seen);
                    j[i] = After(i, j[i] + 1);
                    if (j[i] == n)
                    {
                        at[i] = At.Taking;
                    }
                    break;
                case At.Taking:
                    int number = largest[i] + 1;
                    shared.Set(i, Number, number);
                    for (int k = 0; k < n; k++)
                    {
                        if (k != i && shared.Value(k, Number) == number)
                        {
                            t.Note($"{names[i]} takes number {number}, the same as {names[k]}: a tie goes to the lower thread");
                        }
                    }
                    at[i] = At.Chosen;
                    break;
                case At.Chosen: // leave the doorway and start waiting for the others in turn
                    if (useChoosing)
                    {
                        shared.Set(i, Choosing, 0);
                    }
                    MarkRow(shared, i, "frontier");
                    j[i] = After(i, 0);
                    at[i] = useChoosing ? At.WaitChoosing : At.WaitNumber;
                    break;
                case At.WaitChoosing:
                    if (shared.Get(j[i], Choosing) == 0) // otherwise spin: j is still choosing
                    {
                        at[i] = At.WaitNumber;
                    }
                    break;
                case At.WaitNumber:
                    int other = shared.Get(j[i], Number);
                    if (!GoesFirst(other, j[i], shared.Value(i, Number), i)) // otherwise spin: j goes first
                    {
                        j[i] = After(i, j[i] + 1);
                        at[i] = useChoosing ? At.WaitChoosing : At.WaitNumber;
                        if (j[i] == n) // nobody goes first: enter
                        {
                            at[i] = At.Inside;
                            MarkRow(shared, i, "path");
                            chart.Add("threads inside", step, inside);
                            inside++;
                            chart.Add("threads inside", step, inside);
                            most = Math.Max(most, inside);
                            if (inside > 1)
                            {
                                t.Note($"{inside} threads are in the critical section at once: mutual exclusion is broken");
                            }
                        }
                    }
                    break;
                case At.Inside: // leave the critical section
                    shared.Set(i, Number, 0);
                    chart.Add("threads inside", step, inside);
                    inside--;
                    chart.Add("threads inside", step, inside);
                    entered[i]++;
                    if (entered[i] == rounds)
                    {
                        at[i] = At.Done;
                        MarkRow(shared, i, "done");
                    }
                    else
                    {
                        at[i] = At.Outside;
                        MarkRow(shared, i, "idle");
                    }
                    break;
            }
        }
        t.Set("most inside at once", most);
        return most;
    }

    private static void MarkRow(TracedGrid shared, int i, string state)
    {
        shared.Mark(i, Choosing, state);
        shared.Mark(i, Number, state);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Choosing");
        t.Legend("frontier", "Waiting");
        t.Legend("path", "In critical section");
        t.Legend("done", "Finished");
        Simulate(input.GetProperty("threads").GetInt32(), input.GetProperty("rounds").GetInt32(),
            input.GetProperty("seed").GetUInt64(), input.GetProperty("choosing").GetBoolean(), t);
    }
}
