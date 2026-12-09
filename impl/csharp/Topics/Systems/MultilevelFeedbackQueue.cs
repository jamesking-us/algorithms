// Multilevel feedback queue: several ready queues, each with a longer quantum than the one above.
// A job that uses its whole quantum moves down a queue; one that stops early to wait for I/O
// stays where it is; every so often all jobs are boosted back to the top.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class MultilevelFeedbackQueue
{
    /// <summary>A job: when it arrives, its CPU bursts, and how long it waits for I/O between each two.</summary>
    public record Job(int Arrival, int[] Bursts, int Io);

    /// <summary>Time enough for every job to finish: the CPU only idles before the last arrival or
    /// while some job waits for I/O.</summary>
    private static int Horizon(IReadOnlyList<Job> jobs)
    {
        int total = 0;
        foreach (Job job in jobs)
        {
            total = Math.Max(total, job.Arrival);
        }
        foreach (Job job in jobs)
        {
            total += job.Bursts.Sum() + job.Io * (job.Bursts.Length - 1);
        }
        return total;
    }

    /// <summary>Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
    /// the queue it was taken from. A boost every <paramref name="boost"/> units (0 for never) lifts every
    /// job to queue 0. Return each job's completion time.</summary>
    public static int[] Mlfq(IReadOnlyList<Job> jobs, int[] quanta, int boost, int columns, Tracer t)
    {
        int n = jobs.Count;
        int levels = quanta.Length;
        TracedGrid gantt = t.Table("gantt", Enumerable.Range(1, n).Select(j => $"P{j}").ToList(),
            Enumerable.Range(0, columns).Select(time => time.ToString()).ToList());
        var queues = new List<TracedQueue>();
        for (int k = 0; k < levels; k++)
        {
            queues.Add(t.Queue($"queue {k}"));
        }
        int[] level = new int[n]; // the queue each job belongs to
        int[] burst = new int[n]; // which of its CPU bursts each job is on
        int[] left = jobs.Select(job => job.Bursts[0]).ToArray(); // units left in the current burst
        int[] wake = Enumerable.Repeat(-1, n).ToArray(); // when a job waiting for I/O becomes ready again, or -1
        int[] completion = new int[n];
        int time = 0;
        int finished = 0;
        int running = -1; // the job on the CPU, or -1
        int used = 0; // units of its quantum the running job has used
        while (finished < n)
        {
            if (boost > 0 && time > 0 && time % boost == 0)
            {
                t.Note($"Time {time}: priority boost, every job goes back to queue 0");
                for (int k = 1; k < levels; k++)
                {
                    while (!queues[k].IsEmpty)
                    {
                        int lifted = queues[k].Pop();
                        queues[0].Push(lifted);
                    }
                }
                Array.Fill(level, 0);
                used = 0;
            }
            for (int j = 0; j < n; j++)
            {
                if (jobs[j].Arrival == time || wake[j] == time) // arrives, or its I/O is done
                {
                    wake[j] = -1;
                    queues[level[j]].Push(j + 1);
                }
            }
            // A job in a higher queue takes the CPU at once; the running job keeps its queue.
            if (running >= 0)
            {
                for (int k = 0; k < level[running]; k++)
                {
                    if (!queues[k].IsEmpty)
                    {
                        t.Note($"A job is waiting in queue {k}, above P{running + 1}: preempt P{running + 1}");
                        queues[level[running]].Push(running + 1);
                        running = -1;
                        break;
                    }
                }
            }
            if (running < 0)
            {
                for (int k = 0; k < levels; k++)
                {
                    if (!queues[k].IsEmpty)
                    {
                        running = queues[k].Pop() - 1;
                        used = 0;
                        break;
                    }
                }
            }
            if (running < 0)
            {
                time++; // every job is waiting for I/O or has not arrived
                continue;
            }

            gantt.Set(running, time, level[running]);
            gantt.Mark(running, time, "visited");
            left[running]--;
            used++;
            time++;
            Job job = jobs[running];
            if (left[running] == 0)
            {
                burst[running]++;
                if (burst[running] == job.Bursts.Length)
                {
                    gantt.Mark(running, time - 1, "done");
                    completion[running] = time;
                    finished++;
                }
                else
                {
                    // It gives up the CPU to wait for I/O, so it stays in its queue.
                    left[running] = job.Bursts[burst[running]];
                    wake[running] = time + job.Io;
                    if (burst[running] == 1)
                    {
                        t.Note($"P{running + 1} stops to wait for I/O, so it stays in queue {level[running]}");
                    }
                }
                running = -1;
            }
            else if (used == quanta[level[running]])
            {
                if (level[running] < levels - 1)
                {
                    level[running]++;
                    t.Note($"P{running + 1} used its whole quantum of {used}: down to queue {level[running]}");
                }
                queues[level[running]].Push(running + 1);
                running = -1;
            }
        }
        return completion;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var jobs = input.GetProperty("jobs").EnumerateArray()
            .Select(job => new Job(job.GetProperty("arrival").GetInt32(),
                job.GetProperty("bursts").EnumerateArray().Select(b => b.GetInt32()).ToArray(),
                job.GetProperty("io").GetInt32()))
            .ToList();
        int[] quanta = input.GetProperty("quanta").EnumerateArray().Select(q => q.GetInt32()).ToArray();
        int boost = input.GetProperty("boost").GetInt32();
        t.Set("quanta", string.Join(" ", quanta));
        if (boost > 0)
        {
            t.Set("boost every", boost);
        }
        else
        {
            t.Set("boost every", "never");
        }
        // A first run that records nothing finds how many time units the chart needs.
        int end = Mlfq(jobs, quanta, boost, Horizon(jobs), Tracer.None()).Max();
        Mlfq(jobs, quanta, boost, end, t);
    }
}
