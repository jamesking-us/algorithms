// Dataflow analysis (reaching definitions): for every block of a control-flow graph, work out which
// assignments made earlier may still be in force when control arrives there, by passing sets along the
// edges until nothing changes.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class DataflowAnalysis
{
    /// <summary>Whether definition d is in a set. A set is one integer with bit d set when d is in it.</summary>
    private static bool Has(int set, int d) => (set >> d & 1) != 0;

    /// <summary>
    /// Blocks of straight-line code joined by jumps, and the definitions (assignments) inside them.
    ///
    /// Gen[b] holds the definitions block b makes that are still in force at its end;
    /// Kill[b] holds every other definition of a variable that b assigns.
    /// </summary>
    public sealed class ReachingDefinitions
    {
        private readonly TracedGraph _graph;
        private readonly Tracer _t;
        private readonly int _count;
        private readonly string[] _name;
        private readonly string[] _variable;
        private readonly List<int>[] _predecessors;
        private readonly TracedGrid _table;

        public int[] Gen { get; }
        public int[] Kill { get; }
        /// <summary>IN: the definitions that may reach the start of each block.</summary>
        public int[] Into { get; }
        /// <summary>OUT: those that may reach its end.</summary>
        public int[] Out { get; }

        public ReachingDefinitions(TracedGraph graph, JsonElement definitions, Tracer t)
        {
            _graph = graph;
            _t = t;
            int blocks = graph.Size;
            _count = definitions.GetArrayLength();
            _name = new string[_count];
            _variable = new string[_count];
            int[] home = new int[_count]; // the block each definition is in
            for (int d = 0; d < _count; d++)
            {
                _name[d] = $"d{d + 1}";
                _variable[d] = definitions[d].GetProperty("variable").GetString()!;
                home[d] = definitions[d].GetProperty("block").GetInt32();
            }
            Gen = new int[blocks];
            Kill = new int[blocks];
            for (int d = 0; d < _count; d++)
            {
                int block = home[d];
                for (int other = 0; other < _count; other++)
                {
                    if (other != d && _variable[other] == _variable[d])
                    {
                        if (home[other] != block)
                        {
                            Kill[block] |= 1 << other;
                        }
                        else if (other < d)
                        {
                            Gen[block] &= ~(1 << other); // overwritten later in the same block
                        }
                    }
                }
                Gen[block] |= 1 << d;
            }
            _predecessors = new List<int>[blocks];
            for (int block = 0; block < blocks; block++)
            {
                _predecessors[block] = [];
            }
            foreach ((int u, int v, _) in graph.Edges)
            {
                _predecessors[v].Add(u);
            }
            Into = new int[blocks];
            Out = new int[blocks];

            List<string> rows = [];
            for (int block = 0; block < blocks; block++)
            {
                rows.Add($"IN {graph.Label(block)}");
                rows.Add($"OUT {graph.Label(block)}");
            }
            List<string> columns = [];
            for (int d = 0; d < _count; d++)
            {
                columns.Add($"{_name[d]}: {definitions[d].GetProperty("text").GetString()}");
            }
            _table = t.Table("sets", rows, columns);
            for (int block = 0; block < blocks; block++)
            {
                for (int d = 0; d < _count; d++)
                {
                    if (Has(Gen[block], d))
                    {
                        _table.SetText(2 * block + 1, d, "gen");
                    }
                    else if (Has(Kill[block], d))
                    {
                        _table.SetText(2 * block + 1, d, "kill");
                        _table.Mark(2 * block + 1, d, "rejected");
                    }
                }
            }
        }

        /// <summary>Mark the definitions that have just joined a set.</summary>
        private void Show(int row, int before, int after)
        {
            for (int d = 0; d < _count; d++)
            {
                if (Has(after, d) && !Has(before, d))
                {
                    _table.Mark(row, d, "done");
                }
            }
        }

        /// <summary>
        /// Process blocks from a worklist until no set changes. Returns how many times a block was processed.
        ///
        /// IN[b] is the union of OUT over b's predecessors, and OUT[b] = gen[b] | (IN[b] &amp; ~kill[b]). When
        /// OUT[b] grows, every successor of b has to be looked at again.
        /// </summary>
        public int Analyse()
        {
            TracedQueue worklist = _t.Queue("worklist", "cfg");
            bool[] queued = new bool[_graph.Size];
            bool[] seen = new bool[_graph.Size];
            for (int block = 0; block < _graph.Size; block++)
            {
                queued[block] = true;
                worklist.Push(block);
            }
            int processed = 0;
            while (!worklist.IsEmpty)
            {
                int block = worklist.Pop();
                queued[block] = false;
                processed++;
                _t.Set("blocks processed", processed);
                if (seen[block])
                {
                    _t.Note($"{_graph.Label(block)} again: the OUT set of a block that leads here has grown since "
                        + "it was last processed");
                }
                seen[block] = true;
                _graph.MarkNode(block, "active");

                int arriving = 0;
                foreach (int predecessor in _predecessors[block])
                {
                    _graph.Inspect(predecessor, block);
                    arriving |= Out[predecessor];
                }
                Show(2 * block, Into[block], arriving);
                Into[block] = arriving;

                int leaving = Gen[block] | (arriving & ~Kill[block]);
                if (leaving != Out[block])
                {
                    Show(2 * block + 1, Out[block], leaving);
                    Out[block] = leaving;
                    foreach (int successor in _graph.Neighbors(block))
                    {
                        if (!queued[successor])
                        {
                            queued[successor] = true;
                            worklist.Push(successor);
                        }
                    }
                }
                _graph.MarkNode(block, "visited");
            }
            return processed;
        }

        /// <summary>Which definitions of each variable may reach the start of a block, in words.</summary>
        public string Describe(int block)
        {
            List<string> parts = [];
            bool[] listed = new bool[_count];
            for (int d = 0; d < _count; d++)
            {
                if (listed[d])
                {
                    continue;
                }
                List<string> names = [];
                for (int other = d; other < _count; other++)
                {
                    if (_variable[other] == _variable[d])
                    {
                        listed[other] = true;
                        if (Has(Into[block], other))
                        {
                            names.Add(_name[other]);
                        }
                    }
                }
                parts.Add(names.Count > 0
                    ? $"{_variable[d]} from {string.Join(" or ", names)}"
                    : $"no definition of {_variable[d]}");
            }
            return $"At the start of {_graph.Label(block)}: " + string.Join("; ", parts);
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "In the set");
        t.Legend("rejected", "Killed by this block");
        TracedGraph graph = t.Graph("cfg", input.GetProperty("cfg"));
        var analysis = new ReachingDefinitions(graph, input.GetProperty("definitions"), t);
        analysis.Analyse();
        t.Note(analysis.Describe(graph.Size - 1));
    }
}
