// STRIPS planning in the blocks world. A state is the set of facts that are true, such as
// on(A,B) or clear(C). An action applies when its preconditions are all true, and then deletes
// some facts and adds others. A breadth-first search forward from the start state finds a shortest
// sequence of actions after which every goal fact is true.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class StripsPlanning
{
    private const int Goal = 0, State = 1; // rows of the facts table
    private const string True = "✓";

    /// <summary>A set of facts as the bits of an integer.</summary>
    public static int Mask(IEnumerable<int> facts)
    {
        int bits = 0;
        foreach (int f in facts)
        {
            bits |= 1 << f;
        }
        return bits;
    }

    public sealed class Action(string name, int[] pre, int[] add, int[] delete)
    {
        public string Name { get; } = name;
        public int[] Pre { get; } = pre;
        public int[] Add { get; } = add;
        public int[] Delete { get; } = delete;
        public int PreMask { get; } = Mask(pre);
        public int AddMask { get; } = Mask(add);
        public int DeleteMask { get; } = Mask(delete);
    }

    /// <summary>The facts and actions of the blocks world for the given blocks, and a hand that
    /// holds one block.</summary>
    public sealed class BlocksWorld
    {
        private readonly string[] _blocks;
        public List<string> Facts { get; } = [];
        public List<Action> Actions { get; } = [];

        public BlocksWorld(string[] blocks)
        {
            _blocks = blocks;
            foreach (string x in blocks)
            {
                foreach (string y in blocks)
                {
                    if (x != y)
                    {
                        Facts.Add($"on({x},{y})");
                    }
                }
            }
            foreach (string kind in new[] { "ontable", "clear", "holding" })
            {
                foreach (string x in blocks)
                {
                    Facts.Add($"{kind}({x})");
                }
            }
            Facts.Add("handempty");
            int hand = Fact("handempty");
            foreach (string x in blocks)
            {
                Actions.Add(new Action($"pickup({x})", [Fact($"clear({x})"), Fact($"ontable({x})"), hand],
                    [Fact($"holding({x})")], [Fact($"ontable({x})"), Fact($"clear({x})"), hand]));
            }
            foreach (string x in blocks)
            {
                Actions.Add(new Action($"putdown({x})", [Fact($"holding({x})")],
                    [Fact($"ontable({x})"), Fact($"clear({x})"), hand], [Fact($"holding({x})")]));
            }
            foreach (string x in blocks)
            {
                foreach (string y in blocks.Where(y => y != x))
                {
                    Actions.Add(new Action($"stack({x},{y})", [Fact($"holding({x})"), Fact($"clear({y})")],
                        [Fact($"on({x},{y})"), Fact($"clear({x})"), hand], [Fact($"holding({x})"), Fact($"clear({y})")]));
                }
            }
            foreach (string x in blocks)
            {
                foreach (string y in blocks.Where(y => y != x))
                {
                    Actions.Add(new Action($"unstack({x},{y})", [Fact($"on({x},{y})"), Fact($"clear({x})"), hand],
                        [Fact($"holding({x})"), Fact($"clear({y})")], [Fact($"on({x},{y})"), Fact($"clear({x})"), hand]));
                }
            }
        }

        public int Fact(string name) => Facts.IndexOf(name);

        /// <summary>Is the named fact true in <paramref name="state"/>?</summary>
        private bool Holds(int state, string name) => ((state >> Fact(name)) & 1) != 0;

        /// <summary>The state of towers listed bottom to top, with the hand empty.</summary>
        public int FromTowers(List<List<string>> towers)
        {
            var facts = new List<int> { Fact("handempty") };
            foreach (var tower in towers)
            {
                facts.Add(Fact($"ontable({tower[0]})"));
                for (int k = 1; k < tower.Count; k++)
                {
                    facts.Add(Fact($"on({tower[k]},{tower[k - 1]})"));
                }
                facts.Add(Fact($"clear({tower[^1]})"));
            }
            return Mask(facts);
        }

        /// <summary>A state as its towers, bottom to top, and the block in the hand in brackets: "AC (B)".</summary>
        public string Describe(int state)
        {
            var towers = new List<string>();
            foreach (string x in _blocks)
            {
                if (!Holds(state, $"ontable({x})"))
                {
                    continue;
                }
                string tower = x;
                string top = x;
                while (true)
                {
                    string? above = _blocks.FirstOrDefault(y => y != top && Holds(state, $"on({y},{top})"));
                    if (above == null)
                    {
                        break;
                    }
                    top = above;
                    tower += top;
                }
                towers.Add(tower);
            }
            foreach (string x in _blocks)
            {
                if (Holds(state, $"holding({x})"))
                {
                    towers.Add($"({x})");
                }
            }
            return string.Join(" ", towers);
        }
    }

    public sealed class Planner(BlocksWorld world, Tracer t)
    {
        private readonly TracedGrid _table = t.Table("facts", ["goal", "state"], world.Facts);
        private readonly TracedNodes _tree = t.Nodes("search", "tree");
        private int _shown; // the state the table's state row shows

        /// <summary>Make the state row show <paramref name="state"/>, changing only the facts that differ.</summary>
        private void Show(int state)
        {
            for (int f = 0; f < world.Facts.Count; f++)
            {
                int now = (state >> f) & 1, before = (_shown >> f) & 1;
                if (now == 1 && before == 0)
                {
                    _table.SetText(State, f, True);
                }
                else if (before == 1 && now == 0)
                {
                    _table.Clear(State, f);
                }
            }
            _shown = state;
        }

        /// <summary>Breadth-first search from <paramref name="start"/> to a state containing every
        /// fact of <paramref name="goal"/>.</summary>
        public List<Action>? Search(int start, int goal)
        {
            for (int f = 0; f < world.Facts.Count; f++)
            {
                if (((goal >> f) & 1) == 1)
                {
                    _table.SetText(Goal, f, True);
                }
            }
            TracedNode root = _tree.Create(0, world.Describe(start));
            _tree.Pointer("start", root);
            var views = new Dictionary<int, TracedNode> { [start] = root };
            var cameFrom = new Dictionary<int, (int State, Action Action)>();
            var frontier = new Queue<int>([start]);
            root.Mark("frontier");
            int expanded = 0;
            while (frontier.Count > 0)
            {
                int state = frontier.Dequeue();
                TracedNode view = views[state];
                view.Mark("active");
                Show(state);
                expanded++;
                t.Set("expanded", expanded);
                if ((state & goal) == goal)
                {
                    return Plan(start, state, cameFrom, views);
                }
                foreach (Action action in world.Actions)
                {
                    if ((state & action.PreMask) != action.PreMask)
                    {
                        continue; // a precondition is false
                    }
                    int after = (state & ~action.DeleteMask) | action.AddMask;
                    if (views.ContainsKey(after))
                    {
                        continue; // reached already, by a plan no longer than this one
                    }
                    TracedNode child = _tree.Create(views.Count, world.Describe(after));
                    view.SetChild(action.Name, child);
                    child.Mark("frontier");
                    views[after] = child;
                    cameFrom[after] = (state, action);
                    frontier.Enqueue(after);
                }
                view.Mark("visited");
            }
            t.Note("Every reachable state has been expanded and none satisfies the goal: there is no plan");
            return null;
        }

        /// <summary>Follow the search tree back from the goal state, then carry the plan out from the start.</summary>
        private List<Action> Plan(int start, int end, Dictionary<int, (int State, Action Action)> cameFrom,
            Dictionary<int, TracedNode> views)
        {
            var actions = new List<Action>();
            int state = end;
            while (state != start)
            {
                views[state].Mark("path");
                (state, Action action) = cameFrom[state];
                actions.Add(action);
            }
            views[start].Mark("path");
            actions.Reverse();
            t.Note($"{world.Describe(end)} satisfies the goal: a plan of {actions.Count} actions. Now carry it out");
            Show(start);
            state = start;
            foreach (Action action in actions)
            {
                t.Set("action", action.Name);
                foreach (int f in action.Pre)
                {
                    _table.Get(State, f); // every precondition holds
                }
                foreach (int f in action.Delete)
                {
                    _table.Clear(State, f);
                }
                foreach (int f in action.Add)
                {
                    _table.SetText(State, f, True);
                }
                state = (state & ~action.DeleteMask) | action.AddMask;
            }
            _shown = state;
            t.Set("action", null);
            return actions;
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "In the queue");
        t.Legend("visited", "Expanded");
        t.Legend("active", "Expanding");
        t.Legend("path", "Plan");
        var world = new BlocksWorld(input.GetProperty("blocks").EnumerateArray().Select(e => e.GetString()!).ToArray());
        int goal = Mask(input.GetProperty("goal").EnumerateArray().Select(e => world.Fact(e.GetString()!)));
        var towers = input.GetProperty("start").EnumerateArray()
            .Select(tower => tower.EnumerateArray().Select(e => e.GetString()!).ToList()).ToList();
        new Planner(world, t).Search(world.FromTowers(towers), goal);
    }
}
