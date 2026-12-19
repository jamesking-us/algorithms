// Generational garbage collection: most objects die young, so new objects go into a small nursery
// that is collected often and cheaply. A minor collection traces only the young objects, starting from
// the roots and from the remembered set, copies the survivors into the survivor space, and promotes an
// object that survives a second time into the old generation, which a minor collection never examines.
// The remembered set lists the old objects that point to young ones: the write barrier adds an old
// object to it whenever the program stores a pointer to a young object into it. Without the barrier, a
// young object reachable only from an old one is freed while still in use.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class GenerationalGc
{
    private const int Nursery = 0, Survivor = 1; // rows of the young generation table
    private const int Roots = 0; // the graph node that stands for the roots

    private sealed class Heap
    {
        private readonly Tracer _t;
        private readonly int _size;
        private readonly bool _barrier;
        private readonly TracedGraph _graph;
        private readonly TracedGrid _young;
        private readonly TracedSymbolList _old;
        private readonly TracedSymbolQueue _remembered;
        private readonly List<string> _names = ["roots"]; // by graph node
        private readonly Dictionary<string, int> _number = []; // by name
        private readonly List<string> _where = ["roots"]; // "nursery", "survivor", "old" or "freed", by node
        private readonly List<List<int>> _refs = [[]]; // the objects each one points to, in the order stored
        private List<int> _recorded = []; // the old objects in the remembered set
        private List<int> _nursery = [];
        private List<int> _survivors = [];
        private readonly HashSet<string> _explained = [];

        public Heap(int size, bool barrier, Tracer t)
        {
            _t = t;
            _size = size;
            _barrier = barrier;
            _graph = t.EmptyGraph("heap", true);
            _graph.AddNode("roots");
            _young = t.Table("young generation", ["nursery", "survivor"], Enumerable.Range(0, size).Select(k => k.ToString()).ToList());
            _old = t.SymbolList("old generation");
            _remembered = t.SymbolQueue("remembered set");
        }

        public int Collections { get; private set; }

        public int OldObjects => _where.Count(where => where == "old");

        public int Number(string name) => _number[name];

        public string Where(int node) => _where[node];

        private bool YoungObject(int node) => _where[node] == "nursery" || _where[node] == "survivor";

        private void Explain(string key, string text)
        {
            if (_explained.Add(key))
            {
                _t.Note(text);
            }
        }

        public void Allocate(string name)
        {
            if (_nursery.Count == _size)
            {
                Explain("full", $"The nursery is full: a minor collection runs before {name} can be allocated");
                Minor();
            }
            int node = _graph.AddNode(name);
            _names.Add(name);
            _number[name] = node;
            _where.Add("nursery");
            _refs.Add([]);
            _young.SetText(Nursery, _nursery.Count, name);
            _nursery.Add(node);
            _graph.MarkNode(node, "frontier");
        }

        /// <summary>Store a pointer to <paramref name="target"/> in <paramref name="source"/>. The write barrier runs on every such store.</summary>
        public void Link(int source, int target)
        {
            if (_refs[source].Contains(target))
            {
                return;
            }
            _refs[source].Add(target);
            _graph.AddEdge(source, target);
            if (source != Roots && _where[source] == "old" && YoungObject(target))
            {
                string from = _names[source], to = _names[target];
                if (!_barrier)
                {
                    Explain("no barrier", $"{from} is old and {to} young, but there is no write barrier: nothing records this pointer");
                }
                else if (!_recorded.Contains(source))
                {
                    _recorded.Add(source);
                    _remembered.Push(from);
                    Explain("barrier", $"{from} is old and now points to the young {to}: the write barrier puts {from} in the remembered set");
                }
            }
        }

        public void Unlink(int source, int target)
        {
            if (_refs[source].Remove(target))
            {
                _graph.RemoveEdge(source, target);
            }
        }

        /// <summary>Trace the young objects from the roots and the remembered set, keep the survivors, free the rest.</summary>
        public void Minor()
        {
            Collections++;
            _t.Set("minor collections", Collections);
            var reached = new List<int>();
            void Reach(int node)
            {
                if (YoungObject(node) && !reached.Contains(node))
                {
                    reached.Add(node);
                    _graph.MarkNode(node, "visited");
                }
            }
            foreach (int target in _graph.Neighbors(Roots))
            {
                Reach(target);
            }
            var kept = new List<int>(); // remembered objects, scanned as if they were roots
            while (!_remembered.IsEmpty)
            {
                int node = _number[_remembered.Pop()];
                kept.Add(node);
                Explain("scan", $"{_names[node]} is in the remembered set: the collector follows its pointers as if it were " +
                                "a root, without tracing the rest of the old generation");
                foreach (int target in _graph.Neighbors(node))
                {
                    Reach(target);
                }
            }
            for (int scanned = 0; scanned < reached.Count; scanned++) // the reached objects are the work list
            {
                foreach (int target in _graph.Neighbors(reached[scanned]))
                {
                    Reach(target);
                }
            }
            var promoted = new List<int>();
            var survivors = new List<int>();
            foreach (int node in reached)
            {
                if (_where[node] == "survivor")
                {
                    _where[node] = "old";
                    _old.Append(_names[node]);
                    _graph.MarkNode(node, "done");
                    promoted.Add(node);
                    Explain("promote", $"{_names[node]} has survived a second collection: it is promoted to the old " +
                                       "generation and no minor collection will look at it again");
                }
                else
                {
                    survivors.Add(node);
                }
            }
            List<int> dead = _nursery.Concat(_survivors).Where(node => !reached.Contains(node)).ToList();
            foreach (int node in dead)
            {
                _where[node] = "freed";
                _graph.MarkNode(node, "rejected");
                foreach (int target in _refs[node].ToList())
                {
                    Unlink(node, target);
                }
            }
            for (int k = 0; k < _nursery.Count; k++)
            {
                _young.Clear(Nursery, k);
            }
            for (int k = 0; k < _survivors.Count; k++)
            {
                _young.Clear(Survivor, k);
            }
            for (int k = 0; k < survivors.Count; k++)
            {
                int node = survivors[k];
                _where[node] = "survivor";
                _young.SetText(Survivor, k, _names[node]);
                _graph.MarkNode(node, "frontier");
            }
            _nursery = [];
            _survivors = survivors;
            _recorded = [];
            foreach (int node in kept.Concat(promoted)) // old objects that still point into the young generation stay remembered
            {
                if (!_recorded.Contains(node) && _refs[node].Any(YoungObject))
                {
                    _recorded.Add(node);
                    _remembered.Push(_names[node]);
                }
            }
            for (int node = 1; node < _names.Count; node++)
            {
                foreach (int target in _refs[node])
                {
                    if (_where[node] == "old" && dead.Contains(target))
                    {
                        _graph.MarkEdge(node, target, "rejected");
                        _t.Note($"{_names[node]} still points to {_names[target]}, which has just been freed: no root or " +
                                "remembered object led the collector to it");
                    }
                }
            }
            _t.Set("last collection", $"traced {reached.Count}, freed {dead.Count}, promoted {promoted.Count}");
        }
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Young");
        t.Legend("visited", "Reached");
        t.Legend("done", "Old");
        t.Legend("rejected", "Freed");
        var heap = new Heap(input.GetProperty("nursery").GetInt32(), input.GetProperty("barrier").GetBoolean(), t);
        foreach (JsonElement op in input.GetProperty("ops").EnumerateArray())
        {
            string kind = op[0].GetString()!;
            if (kind == "new")
            {
                string name = op[1].GetString()!;
                t.Set("program", $"new {name}");
                heap.Allocate(name);
            }
            else if (kind == "minor")
            {
                t.Set("program", "collect");
                heap.Minor();
            }
            else
            {
                int source = kind is "root" or "drop" ? Roots : heap.Number(op[1].GetString()!);
                int target = heap.Number(op[op.GetArrayLength() - 1].GetString()!);
                if (heap.Where(source) == "freed" || heap.Where(target) == "freed")
                {
                    continue; // a real program cannot name an object it cannot reach; a script can, so skip it
                }
                t.Set("program", source == Roots ? $"{kind} {op[1].GetString()}" : $"{kind} {op[1].GetString()} -> {op[2].GetString()}");
                if (kind is "root" or "link")
                {
                    heap.Link(source, target);
                }
                else
                {
                    heap.Unlink(source, target);
                }
            }
        }
        t.Set("program", null);
        int old = heap.OldObjects;
        t.Note($"After {heap.Collections} minor collections the old generation holds {old} {(old == 1 ? "object" : "objects")}");
    }
}
