// Task graph and shared task list: tasks with durations and dependencies, and a pool of agents that
// claim work from one shared list. A task goes on the list when everything it depends on is done; an
// idle agent takes the task at the head of the list; the clock jumps to the next finish. A task whose
// attempt fails goes back on the list. The agents are stand-ins: a task simply takes its duration.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class TaskGraphScheduling
{
    private const int State = 0, Agent = 1, Start = 2, End = 3, Tries = 4; // the columns of the board
    private static readonly string[] Columns = ["state", "agent", "start", "end", "tries"];

    /// <summary>Put a task that nothing blocks any more on the shared list.</summary>
    private static void Post(TracedGraph g, TracedGrid board, TracedQueue ready, int u)
    {
        ready.Push(u);
        g.MarkNode(u, "frontier");
        board.SetText(u, State, "ready");
        board.Mark(u, State, "frontier");
    }

    /// <summary>Run every task of the graph with the given number of agents. An edge u -> v says v depends on
    /// u; the graph has no cycle. failures[u] is how many attempts at task u fail before one succeeds. Return
    /// the finish time, and for every task the start of its successful attempt and its end.</summary>
    public static (int Finish, int[] Start, int[] End) Schedule(TracedGraph g, TracedGrid board, TracedQueue ready, Tracer t,
        IReadOnlyList<int> durations, int agents, IReadOnlyList<int> failures)
    {
        int n = g.Size;
        int[] waiting = new int[n]; // dependencies of each task that are not done yet
        foreach (var (_, v, _) in g.Edges)
        {
            waiting[v]++;
        }
        int[] left = failures.ToArray(); // failures still to come
        int[] tries = new int[n];
        int[] start = new int[n];
        int[] end = new int[n];
        int[] holds = Enumerable.Repeat(-1, agents).ToArray(); // the task each agent is working on, -1 if it is idle
        int[] until = new int[agents]; // when that task's attempt ends
        int time = 0;
        t.Set("time", time);
        for (int u = 0; u < n; u++)
        {
            if (waiting[u] == 0)
            {
                Post(g, board, ready, u);
            }
            else
            {
                board.SetText(u, State, "wait");
            }
        }
        int done = 0;
        while (done < n)
        {
            // Every idle agent claims the task at the head of the shared list.
            for (int a = 0; a < agents; a++)
            {
                if (holds[a] < 0 && !ready.IsEmpty)
                {
                    int u = ready.Pop();
                    holds[a] = u;
                    until[a] = time + durations[u];
                    tries[u]++;
                    start[u] = time;
                    g.MarkNode(u, "active");
                    board.SetText(u, State, "run");
                    board.Mark(u, State, "active");
                    board.Set(u, Agent, a + 1);
                    board.Set(u, Start, time);
                    board.Set(u, Tries, tries[u]);
                }
            }
            // Nothing changes until an attempt ends: the clock jumps to the earliest end.
            time = -1;
            for (int a = 0; a < agents; a++)
            {
                if (holds[a] >= 0 && (time < 0 || until[a] < time))
                {
                    time = until[a];
                }
            }
            t.Set("time", time);
            for (int a = 0; a < agents; a++)
            {
                if (holds[a] < 0 || until[a] != time)
                {
                    continue;
                }
                int u = holds[a];
                holds[a] = -1;
                if (left[u] > 0) // the attempt failed: back on the list for whoever is free
                {
                    left[u]--;
                    g.MarkNode(u, "rejected");
                    board.SetText(u, State, "fail");
                    board.Mark(u, State, "rejected");
                    t.Note($"The attempt at {g.Label(u)} fails at time {time}: the task goes back on the list");
                    ready.Push(u);
                    continue;
                }
                done++;
                end[u] = time;
                g.MarkNode(u, "done");
                board.Set(u, End, time);
                board.SetText(u, State, "done");
                board.Mark(u, State, "done");
                foreach (int v in g.Neighbors(u))
                {
                    waiting[v]--;
                    if (waiting[v] == 0)
                    {
                        Post(g, board, ready, v); // its last dependency is done: no longer blocked
                    }
                }
            }
        }
        return (time, start, end);
    }

    private static List<int> Ints(JsonElement list) => list.EnumerateArray().Select(v => v.GetInt32()).ToList();

    private static List<string> Labels(TracedGraph g) => Enumerable.Range(0, g.Size).Select(g.Label).ToList();

    /// <summary>The finish time with a pool of the given size, worked out without drawing anything.</summary>
    private static int FinishTime(JsonElement input, int agents)
    {
        Tracer quiet = Tracer.None();
        TracedGraph g = quiet.Graph("tasks", input.GetProperty("graph"));
        TracedGrid board = quiet.Table("board", Labels(g), Columns);
        return Schedule(g, board, quiet.Queue("task list"), quiet, Ints(input.GetProperty("durations")), agents,
            Ints(input.GetProperty("failures"))).Finish;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Ready");
        t.Legend("active", "Running");
        t.Legend("done", "Done");
        t.Legend("rejected", "Failed");
        t.Legend("path", "This run");
        TracedGraph g = t.Graph("tasks", input.GetProperty("graph"));
        int n = g.Size;
        TracedGrid board = t.Table("board", Labels(g), Columns);
        TracedQueue ready = t.Queue("task list", of: "tasks");
        int agents = input.GetProperty("agents").GetInt32();
        Schedule(g, board, ready, t, Ints(input.GetProperty("durations")), agents, Ints(input.GetProperty("failures")));
        // The same plan with pools of other sizes.
        TracedGrid pool = t.Table("pool", ["1 agent", "2 agents", "3 agents", "no limit"], ["finish time"]);
        for (int k = 1; k <= 3; k++)
        {
            pool.Set(k - 1, 0, FinishTime(input, k));
            if (k == agents)
            {
                pool.Mark(k - 1, 0, "path");
            }
        }
        int shortest = FinishTime(input, n); // an agent for every task: only the dependencies hold anything back
        pool.Set(3, 0, shortest);
        t.Note($"With an agent for every task the plan still takes {shortest}: the chains of dependent tasks, not the size of the pool, set that floor");
    }
}
