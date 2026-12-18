// Work stealing: every worker has its own double-ended queue of tasks. A worker takes tasks from the
// front of its own queue, and puts the subtasks a task spawns there too. A worker with nothing to do picks
// another worker at random and steals the task at the back of that worker's queue. The same workload is
// then run with no stealing and with one queue shared by all, to compare the finish times. The tasks are
// stand-ins: each takes its given number of time units and may spawn further tasks when it ends.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class WorkStealing
{
    /// <summary>A worker's queue as a row of the table. Slot 0 is the back, where thieves take; the owner
    /// pushes and takes at the other end. Slots count from the right-hand side of the row, so the front
    /// of the queue is its left-most task.</summary>
    public sealed class Deque(TracedGrid table, int row)
    {
        private readonly LinkedList<int> _tasks = []; // back first
        private int _back; // the slot of the task at the back

        public bool IsEmpty => _tasks.Count == 0;
        public int Widest { get; private set; } // the most slots ever in use

        private int Column(int slot) => table.Cols - 1 - slot;

        public void PushFront(int task)
        {
            if (_tasks.Count == 0)
            {
                _back = 0; // an empty queue starts again at the edge
            }
            int slot = _back + _tasks.Count;
            _tasks.AddLast(task);
            Widest = Math.Max(Widest, slot + 1);
            table.Set(row, Column(slot), task + 1);
        }

        public int TakeFront()
        {
            int task = _tasks.Last!.Value;
            _tasks.RemoveLast();
            table.Clear(row, Column(_back + _tasks.Count));
            return task;
        }

        public int StealBack()
        {
            table.Get(row, Column(_back)); // the thief looks at the far end of the queue
            table.Clear(row, Column(_back));
            _back++;
            int task = _tasks.First!.Value;
            _tasks.RemoveFirst();
            return task;
        }
    }

    /// <summary>The tasks' durations, the tasks each spawns when it ends, each worker's tasks at the
    /// start (front first), and the seed of the thieves' choices.</summary>
    public sealed record Workload(int[] Durations, int[][] Spawns, int[][] Start, ulong Seed);

    /// <summary>Run every task. `mode` is "steal", "none" (a worker with an empty queue stays idle) or
    /// "shared" (one queue for all, served in order). Time moves in units: in each, the idle workers look
    /// for work in turn, then every busy worker works one unit. Return the finish time, the number of
    /// steals, and the most slots any queue needed.</summary>
    public static (int Time, int Steals, int Widest) Simulate(TracedGrid queues, TracedGrid timeline, Tracer t,
        Workload work, string mode, Prng prng)
    {
        int workers = work.Start.Length;
        Deque[] deques = Enumerable.Range(0, workers).Select(w => new Deque(queues, w)).ToArray();
        var shared = new Queue<int>();
        int left = 0; // tasks not finished yet
        for (int w = 0; w < workers; w++)
        {
            int[] tasks = work.Start[w];
            if (mode == "shared")
            {
                foreach (int task in tasks)
                {
                    shared.Enqueue(task);
                }
            }
            else
            {
                for (int k = tasks.Length - 1; k >= 0; k--) // the first task of the list ends up at the front
                {
                    deques[w].PushFront(tasks[k]);
                }
            }
            left += tasks.Length;
        }
        var running = new int[workers];
        Array.Fill(running, -1);
        var remaining = new int[workers];
        var stolen = new bool[workers];
        int steals = 0;
        int misses = 0; // attempts to steal from a worker whose queue was empty
        int time = 0;
        while (left > 0)
        {
            t.Set("time", time);
            for (int w = 0; w < workers; w++)
            {
                if (running[w] >= 0)
                {
                    continue;
                }
                int task = -1;
                stolen[w] = false;
                if (mode == "shared")
                {
                    if (shared.Count > 0)
                    {
                        task = shared.Dequeue();
                    }
                }
                else if (!deques[w].IsEmpty)
                {
                    task = deques[w].TakeFront();
                }
                else if (mode == "steal" && workers > 1)
                {
                    int victim = prng.NextInt(workers - 1); // any worker but itself
                    if (victim >= w)
                    {
                        victim++;
                    }
                    if (!deques[victim].IsEmpty)
                    {
                        task = deques[victim].StealBack();
                        stolen[w] = true;
                        steals++;
                        t.Set("steals", steals);
                    }
                    else
                    {
                        misses++;
                        t.Set("failed steal attempts", misses);
                    }
                }
                if (task >= 0)
                {
                    running[w] = task;
                    remaining[w] = work.Durations[task];
                }
            }
            for (int w = 0; w < workers; w++)
            {
                int task = running[w];
                if (task < 0)
                {
                    continue;
                }
                timeline.Set(w, time, task + 1);
                timeline.Mark(w, time, stolen[w] ? "frontier" : "done");
                remaining[w]--;
                if (remaining[w] > 0)
                {
                    continue;
                }
                running[w] = -1;
                left--;
                foreach (int child in work.Spawns[task]) // subtasks go to the front of the queue of the worker that made them
                {
                    left++;
                    if (mode == "shared")
                    {
                        shared.Enqueue(child);
                    }
                    else
                    {
                        deques[w].PushFront(child);
                    }
                }
            }
            time++;
        }
        return (time, steals, deques.Max(deque => deque.Widest));
    }

    /// <summary>The same simulation with nothing drawn, in tables large enough for any run: a queue never
    /// holds more than every task, and some worker is busy in every time unit.</summary>
    public static (int Time, int Steals, int Widest) DryRun(Workload work, string mode)
    {
        Tracer quiet = Tracer.None();
        List<string> workers = Enumerable.Repeat("", work.Start.Length).ToList();
        return Simulate(quiet.Table("queues", workers, Enumerable.Repeat("", work.Durations.Length).ToList()),
            quiet.Table("timeline", workers, Enumerable.Repeat("", work.Durations.Sum()).ToList()), quiet, work, mode,
            new Prng(work.Seed));
    }

    private static int[][] Lists(JsonElement lists) =>
        lists.EnumerateArray().Select(list => list.EnumerateArray().Select(item => item.GetInt32()).ToArray()).ToArray();

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Own task");
        t.Legend("frontier", "Stolen task");
        t.Legend("path", "This run");
        var work = new Workload(input.GetProperty("durations").EnumerateArray().Select(d => d.GetInt32()).ToArray(),
            Lists(input.GetProperty("spawns")), Lists(input.GetProperty("queues")), input.GetProperty("seed").GetUInt64());
        int workers = work.Start.Length;
        var sized = DryRun(work, "steal"); // how large the two tables must be
        TracedGrid queues = t.Table("queues", Enumerable.Range(1, workers).Select(w => $"queue {w}").ToList(),
            Enumerable.Repeat("", sized.Widest).ToList());
        TracedGrid timeline = t.Table("timeline", Enumerable.Range(1, workers).Select(w => $"worker {w}").ToList(),
            Enumerable.Range(0, sized.Time).Select(s => s.ToString()).ToList());
        t.Set("steals", 0);
        t.Set("failed steal attempts", 0);
        var (finish, steals, _) = Simulate(queues, timeline, t, work, "steal", new Prng(work.Seed));
        TracedGrid compare = t.Table("finish time", ["work stealing", "no stealing", "one shared queue"], ["time"]);
        compare.Set(0, 0, finish);
        compare.Mark(0, 0, "path");
        int alone = DryRun(work, "none").Time;
        compare.Set(1, 0, alone);
        int together = DryRun(work, "shared").Time;
        compare.Set(2, 0, together);
        t.Note($"With {steals} {(steals == 1 ? "steal" : "steals")} the work is done at time {finish}. Without "
            + $"stealing it takes {alone}; one shared queue takes {together}, but every take from it is a point "
            + "where the workers contend");
    }
}
