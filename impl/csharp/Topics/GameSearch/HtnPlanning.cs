// Hierarchical task network planning in a small travel domain. The planner is given a task, not a
// goal: travel(home, office). A compound task is decomposed by the first of its methods whose
// precondition holds into subtasks, and those in turn, until only primitive actions remain; each action
// is applied to the state when its preconditions hold. If a later task cannot be done, the planner
// backtracks to the latest choice and tries that task's next method. For contrast, a breadth-first
// search over the same primitive actions, with no methods to guide it, looks for any sequence that
// reaches the destination.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class HtnPlanning
{
    private const int At = 0, Cash = 1, Ticket = 2; // the columns of the state table
    private static readonly string[] Methods = ["by taxi", "on foot", "by train"]; // tried in this order

    /// <summary>A task: travel, walk, taxi or train between two places, or buy a ticket at a station (B unused).</summary>
    private sealed record Job(string Kind, int A, int B);

    /// <summary>Where the traveller is, their cash, and whether they hold a ticket.</summary>
    private readonly record struct State(int At, int Cash, bool Ticket);

    private sealed class Domain(List<string> places, List<string> stations, int[][] distance, int walkLimit, int taxiBase,
        int ticketPrice)
    {
        public readonly List<string> Places = places;
        public readonly List<int> Stations = stations.Select(s => places.IndexOf(s)).ToList();

        public int Fare(int a, int b) => taxiBase + distance[a][b];

        public int NearestStation(int place)
        {
            int best = Stations[0];
            foreach (int s in Stations)
            {
                if (distance[place][s] < distance[place][best]) best = s;
            }
            return best;
        }

        /// <summary>The state after a primitive action, or null if a precondition is false.</summary>
        public State? Apply(Job action, State state)
        {
            switch (action.Kind)
            {
                case "walk":
                    if (state.At != action.A || distance[action.A][action.B] > walkLimit) return null;
                    return state with { At = action.B };
                case "taxi":
                    if (state.At != action.A || state.Cash < Fare(action.A, action.B)) return null;
                    return new State(action.B, state.Cash - Fare(action.A, action.B), state.Ticket);
                case "buy":
                    if (state.At != action.A || state.Ticket || state.Cash < ticketPrice) return null;
                    return new State(state.At, state.Cash - ticketPrice, true);
                default: // train
                    if (state.At != action.A || !state.Ticket || !Stations.Contains(action.A) || !Stations.Contains(action.B))
                    {
                        return null;
                    }
                    return new State(action.B, state.Cash, false);
            }
        }

        public string Name(Job task) =>
            task.Kind == "buy" ? $"buy({Places[task.A]})" : $"{task.Kind}({Places[task.A]},{Places[task.B]})";

        /// <summary>The subtasks method m gives travel(x, y), or null if its precondition is false.</summary>
        public List<Job>? Method(int m, Job task, State state)
        {
            int x = task.A, y = task.B;
            if (m == 0) return state.Cash >= Fare(x, y) ? [new Job("taxi", x, y)] : null; // by taxi, if the fare can be paid
            if (m == 1) return distance[x][y] <= walkLimit ? [new Job("walk", x, y)] : null; // on foot, if close enough
            int sx = NearestStation(x), sy = NearestStation(y); // by train, between different stations
            if (sx == sy) return null;
            var subtasks = new List<Job>();
            if (x != sx) subtasks.Add(new Job("travel", x, sx));
            subtasks.Add(new Job("buy", sx, -1));
            subtasks.Add(new Job("train", sx, sy));
            if (sy != y) subtasks.Add(new Job("travel", sy, y));
            return subtasks;
        }
    }

    /// <summary>A task in the decomposition tree: its node on screen and the entries built below it.</summary>
    private sealed class Entry(TracedNode node)
    {
        public readonly TracedNode Node = node;
        public List<Entry> Children = [];
    }

    private sealed class Planner
    {
        private readonly Domain domain;
        private readonly Tracer t;
        public readonly TracedNodes Tree;
        private readonly TracedGrid _stateTable;
        private readonly TracedSymbolStack _plan;
        private State? _shown;
        public int Decompositions;
        public Entry? Root;

        public Planner(Domain domain, Tracer t)
        {
            this.domain = domain;
            this.t = t;
            Tree = t.Nodes("decomposition", "tree");
            _stateTable = t.Table("state", ["now"], ["at", "cash", "ticket"]);
            _plan = t.SymbolStack("plan");
        }

        /// <summary>Make the state table show the state, changing only the cells that differ.</summary>
        private void Show(State state)
        {
            if (_shown?.At != state.At) _stateTable.SetText(0, At, domain.Places[state.At]);
            if (_shown?.Cash != state.Cash) _stateTable.Set(0, Cash, state.Cash);
            if (_shown?.Ticket != state.Ticket) _stateTable.SetText(0, Ticket, state.Ticket ? "yes" : "no");
            _shown = state;
        }

        private void Count()
        {
            Decompositions++;
            t.Set("tasks expanded", Decompositions);
        }

        /// <summary>Mark an entry and everything below it as abandoned.</summary>
        private static void Reject(Entry entry)
        {
            entry.Node.Mark("rejected");
            foreach (Entry child in entry.Children) Reject(child);
        }

        /// <summary>Remove what an earlier, abandoned attempt built below a task that is tried again.</summary>
        private void Discard(Entry entry)
        {
            foreach (Entry child in entry.Children)
            {
                Discard(child);
                Tree.Free(child.Node);
            }
            entry.Children = [];
        }

        private Entry Add(Entry parent, string field, int value, string label)
        {
            var child = new Entry(Tree.Create(value, label));
            parent.Node.SetChild(field, child.Node);
            parent.Children.Add(child);
            return child;
        }

        /// <summary>Plan the tasks on the agenda in order, from the state. Return the actions, or null.</summary>
        public List<Job>? Seek(State state, List<(Job Task, Entry Entry)> agenda)
        {
            if (agenda.Count == 0) return [];
            (Job task, Entry entry) = agenda[0];
            List<(Job, Entry)> rest = agenda.GetRange(1, agenda.Count - 1);
            TracedNode node = entry.Node;
            Show(state);
            Count();
            if (task.Kind != "travel")
            {
                node.Mark("active");
                State? after = domain.Apply(task, state);
                if (after is null)
                {
                    node.Mark("rejected");
                    t.Note($"{domain.Name(task)} cannot be done: a precondition is false");
                    return null;
                }
                _plan.Push(domain.Name(task));
                node.Mark("done");
                List<Job>? rested = Seek(after.Value, rest);
                if (rested is null)
                {
                    _plan.Pop();
                    Show(state);
                    return null;
                }
                rested.Insert(0, task);
                return rested;
            }
            Discard(entry);
            node.Mark("active");
            for (int m = 0; m < Methods.Length; m++)
            {
                List<Job>? subtasks = domain.Method(m, task, state);
                Entry method = Add(entry, $"m{m + 1}", m + 1, Methods[m]);
                if (subtasks is null)
                {
                    method.Node.Mark("rejected");
                    continue;
                }
                method.Node.Mark("frontier");
                var children = new List<(Job, Entry)>();
                for (int k = 0; k < subtasks.Count; k++)
                {
                    children.Add((subtasks[k], Add(method, $"s{k + 1}", k + 1, domain.Name(subtasks[k]))));
                }
                children.AddRange(rest);
                List<Job>? plan = Seek(state, children);
                if (plan is not null)
                {
                    method.Node.Mark("done");
                    node.Mark("done");
                    return plan;
                }
                Reject(method);
                Show(state);
                t.Note($"{domain.Name(task)} {Methods[m]} leads to a dead end: back up and try the next method");
            }
            node.Mark("rejected");
            if (entry != Root)
            {
                t.Note($"No method of {domain.Name(task)} works from here: it fails, and so does the choice above it");
            }
            return null;
        }
    }

    /// <summary>Breadth-first search over the primitive actions alone. Return the number of states expanded
    /// and the length of the shortest plan (-1 if there is none).</summary>
    private static (int Expanded, int Length) FlatSearch(Domain domain, State start, int goal)
    {
        int n = domain.Places.Count;
        var actions = new List<Job>();
        for (int a = 0; a < n; a++)
        {
            for (int b = 0; b < n; b++)
            {
                if (a == b) continue;
                actions.Add(new Job("walk", a, b));
                actions.Add(new Job("taxi", a, b));
            }
        }
        foreach (int s in domain.Stations)
        {
            actions.Add(new Job("buy", s, -1));
            foreach (int s2 in domain.Stations)
            {
                if (s != s2) actions.Add(new Job("train", s, s2));
            }
        }
        var depth = new Dictionary<State, int> { [start] = 0 };
        var frontier = new Queue<State>();
        frontier.Enqueue(start);
        int expanded = 0;
        while (frontier.Count > 0)
        {
            State state = frontier.Dequeue();
            expanded++;
            if (state.At == goal) return (expanded, depth[state]);
            foreach (Job action in actions)
            {
                State? after = domain.Apply(action, state);
                if (after is { } next && !depth.ContainsKey(next))
                {
                    depth[next] = depth[state] + 1;
                    frontier.Enqueue(next);
                }
            }
        }
        return (expanded, -1);
    }

    /// <summary>Plan travel(start, goal) with the methods, then compare with a flat search.</summary>
    private static List<Job>? HtnPlan(Domain domain, int start, int goal, int cash, Tracer t)
    {
        var planner = new Planner(domain, t);
        var task = new Job("travel", start, goal);
        var root = new Entry(planner.Tree.Create(0, domain.Name(task)));
        planner.Root = root;
        var state = new State(start, cash, false);
        List<Job>? plan = planner.Seek(state, [(task, root)]);
        if (plan is null)
        {
            t.Note($"Every method has been tried: there is no way to do {domain.Name(task)} with {cash} in cash");
        }
        else
        {
            t.Note($"A plan of {plan.Count} actions, found by expanding {planner.Decompositions} tasks");
        }
        (int expanded, int length) = FlatSearch(domain, state, goal);
        t.Set("flat search expanded", expanded);
        if (length < 0)
        {
            t.Note($"A breadth-first search over the primitive actions expands all {expanded} reachable states and also finds no plan");
        }
        else
        {
            t.Note($"A breadth-first search over the primitive actions, with no methods, expands {expanded} states to find a plan of {length} actions");
        }
        return plan;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("active", "Expanding");
        t.Legend("frontier", "Method chosen");
        t.Legend("done", "Done");
        t.Legend("rejected", "Failed");
        List<string> places = input.GetProperty("places").EnumerateArray().Select(p => p.GetString()!).ToList();
        List<string> stations = input.GetProperty("stations").EnumerateArray().Select(p => p.GetString()!).ToList();
        int[][] distance = input.GetProperty("distance").EnumerateArray()
            .Select(row => row.EnumerateArray().Select(d => d.GetInt32()).ToArray()).ToArray();
        var domain = new Domain(places, stations, distance, input.GetProperty("walk_limit").GetInt32(),
            input.GetProperty("taxi_base").GetInt32(), input.GetProperty("ticket_price").GetInt32());
        HtnPlan(domain, places.IndexOf(input.GetProperty("start").GetString()!), places.IndexOf(input.GetProperty("goal").GetString()!),
            input.GetProperty("cash").GetInt32(), t);
    }
}
