// Round-robin scheduling: each ready job in turn gets the CPU for at most one quantum, then
// goes to the back of the queue.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class RoundRobinScheduling
{
    /// <summary>When the last job finishes: the CPU idles only while no job has arrived.</summary>
    private static int FinishTime(IReadOnlyList<(int Arrival, int Burst)> jobs)
    {
        int time = 0;
        foreach (var (arrival, burst) in jobs.OrderBy(job => job.Arrival).ThenBy(job => job.Burst))
        {
            time = Math.Max(time, arrival) + burst;
        }
        return time;
    }

    /// <summary>Jobs that arrive at this time join the back of the ready queue, in input order.</summary>
    private static void Admit(IReadOnlyList<(int Arrival, int Burst)> jobs, int time, TracedQueue ready)
    {
        for (int j = 0; j < jobs.Count; j++)
        {
            if (jobs[j].Arrival == time)
            {
                ready.Push(j + 1);
            }
        }
    }

    /// <summary>Run every job to completion. Row j of the Gantt chart shows, in each time unit job j runs,
    /// how much work it has left. Return each job's completion time.</summary>
    public static int[] RoundRobin(IReadOnlyList<(int Arrival, int Burst)> jobs, int quantum, Tracer t)
    {
        int n = jobs.Count;
        var names = Enumerable.Range(1, n).Select(j => $"P{j}").ToList();
        var times = Enumerable.Range(0, FinishTime(jobs)).Select(time => time.ToString()).ToList();
        TracedGrid gantt = t.Table("gantt", names, times);
        TracedQueue ready = t.Queue("ready");
        int[] remaining = jobs.Select(job => job.Burst).ToArray();
        int[] completion = new int[n];
        int time = 0;
        int finished = 0;
        int last = -1; // the job that ran most recently
        int switches = 0;
        t.Set("context switches", switches);
        Admit(jobs, time, ready);
        while (finished < n)
        {
            if (ready.IsEmpty)
            {
                time++; // nothing is ready: the CPU idles
                Admit(jobs, time, ready);
                continue;
            }
            int job = ready.Pop() - 1;
            if (last >= 0 && last != job)
            {
                switches++; // save one job's registers, load another's
                t.Set("context switches", switches);
            }
            last = job;

            int slice = Math.Min(quantum, remaining[job]);
            for (int unit = 0; unit < slice; unit++)
            {
                remaining[job]--;
                gantt.Set(job, time, remaining[job]);
                gantt.Mark(job, time, "visited");
                time++;
                Admit(jobs, time, ready); // a job arriving now queues ahead of the one being preempted
            }

            if (remaining[job] > 0)
            {
                ready.Push(job + 1); // the quantum is used up: back of the queue
            }
            else
            {
                gantt.Mark(job, time - 1, "done");
                completion[job] = time;
                finished++;
            }
        }

        int total = 0;
        for (int j = 0; j < n; j++)
        {
            total += completion[j] - jobs[j].Arrival;
        }
        t.Set("average turnaround", (double)total / n);
        return completion;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int quantum = input.GetProperty("quantum").GetInt32();
        t.Set("quantum", quantum);
        var jobs = input.GetProperty("jobs").EnumerateArray()
            .Select(job => (job[0].GetInt32(), job[1].GetInt32())).ToList();
        RoundRobin(jobs, quantum, t);
    }
}
