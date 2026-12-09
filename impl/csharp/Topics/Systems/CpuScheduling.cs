// CPU scheduling: first come first served, shortest job first and shortest remaining time
// first, run on the same jobs and drawn as one Gantt chart.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class CpuScheduling
{
    public static readonly string[] Policies = ["FCFS", "SJF", "SRTF"];

    /// <summary>When the last job finishes. None of the three policies idles while a job is waiting,
    /// so it is the same for all of them.</summary>
    public static int FinishTime(IReadOnlyList<(int Arrival, int Burst)> jobs)
    {
        int time = 0;
        foreach (var (arrival, burst) in jobs.OrderBy(job => job.Arrival).ThenBy(job => job.Burst))
        {
            time = Math.Max(time, arrival) + burst;
        }
        return time;
    }

    /// <summary>The key the ready queue is ordered by: what each policy means by "next".</summary>
    private static int Priority(string policy, int arrival, int burst, int remaining) => policy switch
    {
        "FCFS" => arrival,
        "SJF" => burst,
        _ => remaining,
    };

    /// <summary>Run every job to completion under policy number <paramref name="row"/>, one time unit at a
    /// time, writing the job that holds the CPU into that row of the Gantt chart and each job's times into
    /// that column of the two tables. Return each job's waiting time.</summary>
    private static int[] Schedule(IReadOnlyList<(int Arrival, int Burst)> jobs, int row, TracedGrid gantt,
        TracedGrid waiting, TracedGrid turnarounds, TracedPriorityQueue ready, Tracer t)
    {
        string policy = Policies[row];
        int n = jobs.Count;
        int[] remaining = jobs.Select(job => job.Burst).ToArray();
        int[] waits = new int[n];
        int time = 0;
        int running = -1; // the job on the CPU, or -1
        int finished = 0;
        while (finished < n)
        {
            for (int j = 0; j < n; j++)
            {
                if (jobs[j].Arrival == time) // job j arrives: it joins the ready queue
                {
                    ready.Push(j + 1, Priority(policy, jobs[j].Arrival, jobs[j].Burst, remaining[j]));
                }
            }
            // Only SRTF takes the CPU away from a running job, and only for strictly less work left.
            if (running >= 0 && policy == "SRTF" && !ready.IsEmpty && ready.MinPriority < remaining[running])
            {
                t.Note($"The front of the ready queue needs {(int)ready.MinPriority} units, fewer than the {remaining[running]} P{running + 1} has left: preempt P{running + 1}");
                ready.Push(running + 1, remaining[running]);
                running = -1;
            }
            if (running < 0 && !ready.IsEmpty)
            {
                running = ready.Pop() - 1;
            }
            if (running < 0)
            {
                time++; // nothing has arrived: the CPU idles
                continue;
            }

            gantt.Set(row, time, running + 1);
            gantt.Mark(row, time, "visited");
            remaining[running]--;
            time++;
            if (remaining[running] == 0)
            {
                int turnaround = time - jobs[running].Arrival;
                waits[running] = turnaround - jobs[running].Burst; // time spent ready but not running
                gantt.Mark(row, time - 1, "done");
                waiting.Set(running, row, waits[running]);
                turnarounds.Set(running, row, turnaround);
                finished++;
                running = -1;
            }
        }
        t.Set($"{policy} average wait", (double)waits.Sum() / n);
        return waits;
    }

    /// <summary>Schedule the jobs under each policy in turn. Return the waiting times, one list per policy.</summary>
    public static List<int[]> Compare(IReadOnlyList<(int Arrival, int Burst)> jobs, Tracer t)
    {
        int n = jobs.Count;
        var described = Enumerable.Range(0, n)
            .Select(j => $"P{j + 1} arrives at {jobs[j].Arrival}, needs {jobs[j].Burst}").ToList();
        TracedGrid waiting = t.Table("waiting time", described, Policies);
        TracedGrid turnarounds = t.Table("turnaround time", Enumerable.Range(1, n).Select(j => $"P{j}").ToList(), Policies);
        var times = Enumerable.Range(0, FinishTime(jobs)).Select(time => time.ToString()).ToList();
        TracedGrid gantt = t.Table("gantt", Policies, times);
        TracedPriorityQueue ready = t.PriorityQueue("ready");

        var waits = new List<int[]>();
        string[] explanations =
        [
            "First come, first served: the ready queue is ordered by arrival time",
            "Shortest job first: ordered by burst length, and a running job is never interrupted",
            "Shortest remaining time first: ordered by time left, and a newcomer with less left preempts",
        ];
        for (int row = 0; row < Policies.Length; row++)
        {
            t.Note(explanations[row]);
            waits.Add(Schedule(jobs, row, gantt, waiting, turnarounds, ready, t));
        }
        return waits;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var jobs = input.GetProperty("jobs").EnumerateArray()
            .Select(job => (job[0].GetInt32(), job[1].GetInt32())).ToList();
        Compare(jobs, t);
    }
}
