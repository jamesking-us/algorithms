// Dining philosophers: n philosophers sit at a round table with a fork between each pair, and a
// philosopher needs both neighbouring forks to eat. If each picks up the left fork and then waits
// for the right one, all of them can end up holding one fork and waiting for ever: a deadlock.
// Two fixes: take the lower-numbered fork first (resource ordering), or have a waiter who lets at
// most n - 1 philosophers sit down at once. A seeded scheduler runs one philosopher's step at a time.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

/// <summary>Philosopher i is node i of the graph and fork j is node n + j. Fork i lies on
/// philosopher i's left and fork i + 1 (mod n) on the right.</summary>
public sealed class DiningPhilosophers
{
    private enum At { Thinking, Hungry, HasFirst, Eating, Done }

    private const int MaxSteps = 300; // the scheduler stops here even if some philosopher has not finished

    private readonly TracedGraph _g;
    private readonly int _n;
    private readonly string _strategy;
    private readonly int _meals;
    private readonly Prng _prng;
    private readonly Tracer _t;
    private readonly At[] _at;
    private readonly int[] _eaten;
    private readonly int[] _holder; // who holds each fork, -1 if it is on the table
    private int _seated; // for the waiter: how many philosophers are at the table

    public DiningPhilosophers(TracedGraph g, string strategy, int meals, ulong seed, Tracer t)
    {
        _g = g;
        _n = g.Size / 2;
        _strategy = strategy;
        _meals = meals;
        _prng = new Prng(seed);
        _t = t;
        _at = new At[_n];
        _eaten = new int[_n];
        _holder = Enumerable.Repeat(-1, _n).ToArray();
        for (int i = 0; i < _n; i++)
        {
            g.SetValue(i, 0);
        }
    }

    /// <summary>The fork philosopher i picks up first, and the one second.</summary>
    private (int First, int Second) Forks(int i)
    {
        int left = i, right = (i + 1) % _n;
        if (_strategy == "ordered" && right < left)
        {
            return (right, left); // always the lower-numbered fork first
        }
        return (left, right);
    }

    /// <summary>The fork philosopher i is waiting for, or -1.</summary>
    private int Wanted(int i)
    {
        var (first, second) = Forks(i);
        return _at[i] switch
        {
            At.Hungry => first,
            At.HasFirst => second,
            _ => -1,
        };
    }

    private bool CanMove(int i)
    {
        if (_at[i] == At.Done)
        {
            return false;
        }
        if (_at[i] == At.Thinking)
        {
            return _strategy != "waiter" || _seated < _n - 1;
        }
        int fork = Wanted(i);
        return fork < 0 || _holder[fork] < 0;
    }

    /// <summary>Philosopher i takes one step of: sit down hungry, pick up a fork, pick up the
    /// other, finish eating and put both down.</summary>
    private void Step(int i)
    {
        TracedGraph g = _g;
        int n = _n;
        var (first, second) = Forks(i);
        if (_at[i] == At.Thinking)
        {
            if (_strategy == "waiter")
            {
                _seated++;
                _t.Set("seated", _seated);
            }
            _at[i] = At.Hungry;
            g.MarkNode(i, "frontier");
            g.MarkEdge(i, n + first, "active");
        }
        else if (_at[i] == At.Hungry)
        {
            _holder[first] = i;
            g.MarkEdge(i, n + first, "path");
            _at[i] = At.HasFirst;
            g.MarkEdge(i, n + second, "active");
        }
        else if (_at[i] == At.HasFirst)
        {
            _holder[second] = i;
            g.MarkEdge(i, n + second, "path");
            _at[i] = At.Eating;
            g.MarkNode(i, "done");
        }
        else // eating: finish, and put both forks down
        {
            _holder[first] = -1;
            _holder[second] = -1;
            g.MarkEdge(i, n + first, "idle");
            g.MarkEdge(i, n + second, "idle");
            _eaten[i]++;
            g.SetValue(i, _eaten[i]);
            if (_strategy == "waiter")
            {
                _seated--;
                _t.Set("seated", _seated);
            }
            _at[i] = _eaten[i] == _meals ? At.Done : At.Thinking;
            g.MarkNode(i, _at[i] == At.Done ? "visited" : "idle");
        }
    }

    /// <summary>Run until everyone has eaten their meals. Return false if they deadlock.</summary>
    public bool Dine()
    {
        for (int step = 0; step < MaxSteps; step++)
        {
            var hungry = Enumerable.Range(0, _n).Where(i => _at[i] != At.Done).ToList();
            if (hungry.Count == 0)
            {
                _t.Note($"Every philosopher has eaten {_meals} times");
                return true;
            }
            var ready = hungry.Where(CanMove).ToList();
            if (ready.Count == 0)
            {
                Deadlock(hungry);
                return false;
            }
            Step(ready[_prng.NextInt(ready.Count)]);
        }
        return true;
    }

    /// <summary>Nobody can move: mark the forks everyone is waiting for.</summary>
    private void Deadlock(List<int> hungry)
    {
        foreach (int i in hungry)
        {
            int fork = Wanted(i);
            if (fork >= 0)
            {
                _g.MarkEdge(i, _n + fork, "pivot");
            }
        }
        _t.Note("Deadlock: every philosopher holds one fork and waits for a fork another one holds");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Hungry");
        t.Legend("done", "Eating");
        t.Legend("visited", "Finished");
        t.Legend("active", "Reaching for");
        t.Legend("path", "Holding");
        t.Legend("pivot", "Waiting for ever");
        var table = new DiningPhilosophers(t.Graph("table", input.GetProperty("table")),
            input.GetProperty("strategy").GetString()!, input.GetProperty("meals").GetInt32(),
            input.GetProperty("seed").GetUInt64(), t);
        table.Dine();
    }
}
