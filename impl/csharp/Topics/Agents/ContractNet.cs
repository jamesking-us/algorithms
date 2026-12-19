// Contract-net task allocation: a manager announces each task to every worker agent, the workers that
// can do it bid the time at which they would finish it, and the manager awards the task to the earliest
// bid. A worker that already holds as many tasks as it will take declines. The schedule is then compared
// with two allocations that use no bids: dealing the tasks round robin, and dealing them round robin
// while idle workers steal queued tasks from busy ones.
//
// No language model runs here: each worker's estimate is a scripted cost per unit of work, which may
// differ from what the work really costs it.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class ContractNet
{
    private const int Manager = 0; // node 0 of the graph; worker w is node w + 1

    /// <summary>Cost is ticks per unit of each kind of task, 0 where it lacks the skill; Claims is what
    /// it believes those costs are, and bids with.</summary>
    public sealed record Worker(string Name, int[] Cost, int[] Claims)
    {
        public bool Can(int kind) => Cost[kind] > 0;
    }

    public sealed record Job(int Kind, int Size);

    /// <summary>When a worker believes it will finish its queue.</summary>
    private static int PromisedFinish(Worker worker, List<Job> tasks, List<int> queue) =>
        queue.Sum(i => tasks[i].Size * worker.Claims[tasks[i].Kind]);

    /// <summary>Deal the tasks in turn to the next worker that has the skill. Return each worker's queue.</summary>
    public static List<int>[] RoundRobin(List<Worker> workers, List<Job> tasks)
    {
        var queues = workers.Select(_ => new List<int>()).ToArray();
        int turn = 0;
        for (int i = 0; i < tasks.Count; i++)
        {
            while (!workers[turn % workers.Count].Can(tasks[i].Kind))
            {
                turn++;
            }
            queues[turn % workers.Count].Add(i);
            turn++;
        }
        return queues;
    }

    /// <summary>When each worker finishes its queue, at its real costs.</summary>
    public static int[] FinishTimes(List<Worker> workers, List<Job> tasks, List<int>[] queues) =>
        Enumerable.Range(0, workers.Count).Select(w => queues[w].Sum(i => tasks[i].Size * workers[w].Cost[tasks[i].Kind])).ToArray();

    /// <summary>Deal round robin, then let a worker whose queue is empty take the last task from the longest
    /// queue it has the skill for. Return when the last task finishes.</summary>
    public static int WorkStealing(List<Worker> workers, List<Job> tasks)
    {
        var queues = RoundRobin(workers, tasks);
        int n = workers.Count;
        var freeAt = new int[n];
        var retired = new bool[n];
        while (retired.Any(r => !r))
        {
            int w = -1;
            for (int v = 0; v < n; v++)
            {
                if (!retired[v] && (w < 0 || freeAt[v] < freeAt[w]))
                {
                    w = v;
                }
            }
            int task;
            if (queues[w].Count > 0)
            {
                task = queues[w][0];
                queues[w].RemoveAt(0);
            }
            else
            {
                int victim = -1;
                for (int v = 0; v < n; v++)
                {
                    if (queues[v].Count > 0 && workers[w].Can(tasks[queues[v][^1]].Kind)
                        && (victim < 0 || queues[v].Count > queues[victim].Count))
                    {
                        victim = v;
                    }
                }
                if (victim < 0)
                {
                    retired[w] = true; // nothing left that it can do
                    continue;
                }
                task = queues[victim][^1];
                queues[victim].RemoveAt(queues[victim].Count - 1);
            }
            freeAt[w] += tasks[task].Size * workers[w].Cost[tasks[task].Kind];
        }
        return freeAt.Max();
    }

    /// <summary>Announce every task in order and award it to the earliest bid. Return each worker's tasks
    /// and the number of messages sent.</summary>
    private static (List<int>[] Queues, int Messages) Announce(TracedGraph g, TracedGrid bids, List<Worker> workers,
        List<Job> tasks, List<string> names, int capacity, Tracer t)
    {
        var queues = workers.Select(_ => new List<int>()).ToArray();
        var promised = new int[workers.Count]; // when each worker believes it will be done with what it has won
        int messages = 0;
        for (int i = 0; i < tasks.Count; i++)
        {
            Job task = tasks[i];
            t.Set("announced", names[i]);
            g.MarkNode(Manager, "active");
            messages += workers.Count;
            int best = -1;
            int bestBid = 0;
            for (int w = 0; w < workers.Count; w++)
            {
                if (!workers[w].Can(task.Kind))
                {
                    bids.SetText(i, w, "-");
                    continue;
                }
                if (queues[w].Count >= capacity)
                {
                    bids.SetText(i, w, "busy");
                    g.LabelEdge(Manager, w + 1, "busy");
                    messages++;
                    continue;
                }
                int bid = promised[w] + task.Size * workers[w].Claims[task.Kind];
                bids.Set(i, w, bid);
                g.LabelEdge(Manager, w + 1, $"bid {bid}");
                messages++;
                if (best < 0 || bid < bestBid)
                {
                    best = w;
                    bestBid = bid;
                }
            }
            if (best < 0) // every worker that could do it is full: give it to the one that will be free first
            {
                for (int w = 0; w < workers.Count; w++)
                {
                    if (workers[w].Can(task.Kind) && (best < 0 || promised[w] < promised[best]))
                    {
                        best = w;
                    }
                }
                bestBid = promised[best] + task.Size * workers[best].Claims[task.Kind];
                t.Note($"Every worker that can do {names[i]} is busy: the manager waits for {workers[best].Name}, the first to free up");
                bids.Set(i, best, bestBid);
            }
            bids.Mark(i, best, "done");
            g.LabelEdge(Manager, best + 1, $"award {names[i]}");
            messages++;
            queues[best].Add(i);
            promised[best] = bestBid;
            g.SetValue(best + 1, bestBid);
            t.Set("messages", messages);
        }
        g.MarkNode(Manager, "done");
        return (queues, messages);
    }

    /// <summary>Run the contract net, then compare it with round robin and work stealing. Return the three
    /// finishing times of the last task, in that order.</summary>
    public static int[] Allocate(TracedGraph g, List<Worker> workers, List<Job> tasks, List<string> names, int capacity, Tracer t)
    {
        TracedGrid bids = t.Table("bids", names, workers.Select(w => w.Name).ToList());
        var (queues, messages) = Announce(g, bids, workers, tasks, names, capacity, t);
        int[] actual = FinishTimes(workers, tasks, queues);
        for (int w = 0; w < workers.Count; w++)
        {
            g.SetValue(w + 1, actual[w]);
            int promised = PromisedFinish(workers[w], tasks, queues[w]);
            if (actual[w] > promised)
            {
                g.MarkNode(w + 1, "rejected");
                t.Note($"{workers[w].Name} promised to finish at {promised} but takes until {actual[w]}: its estimates were too low");
            }
        }
        int[] makespans = [actual.Max(), FinishTimes(workers, tasks, RoundRobin(workers, tasks)).Max(), WorkStealing(workers, tasks)];
        TracedArray chart = t.LabelledArray("last task done", makespans, ["contract net", "round robin", "work stealing"]);
        int best = makespans.Min();
        for (int k = 0; k < 3; k++)
        {
            if (makespans[k] == best)
            {
                chart.Mark(k, "done");
            }
        }
        t.Note($"Last task done at tick {makespans[0]} with the contract net, {makespans[1]} round robin, {makespans[2]} with work stealing. The contract net sent {messages} messages; dealing sends {tasks.Count}");
        return makespans;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Announcing");
        t.Legend("done", "Awarded");
        t.Legend("rejected", "Late");
        List<string> kinds = input.GetProperty("kinds").EnumerateArray().Select(k => k.GetString()!).ToList();
        var workers = new List<Worker>();
        foreach (JsonElement spec in input.GetProperty("workers").EnumerateArray())
        {
            int[] cost = spec.GetProperty("cost").EnumerateArray().Select(c => c.GetInt32()).ToArray();
            int[] claims = spec.TryGetProperty("claims", out JsonElement c) ? c.EnumerateArray().Select(x => x.GetInt32()).ToArray() : cost;
            workers.Add(new Worker(spec.GetProperty("name").GetString()!, cost, claims));
        }
        var tasks = new List<Job>();
        var names = new List<string>();
        foreach (JsonElement task in input.GetProperty("tasks").EnumerateArray())
        {
            string kind = task.GetProperty("kind").GetString()!;
            int size = task.GetProperty("size").GetInt32();
            tasks.Add(new Job(kinds.IndexOf(kind), size));
            names.Add($"{task.GetProperty("name").GetString()} {kind} {size}");
        }
        TracedGraph g = t.Graph("agents", input.GetProperty("graph"));
        Allocate(g, workers, tasks, names, input.GetProperty("capacity").GetInt32(), t);
    }
}
