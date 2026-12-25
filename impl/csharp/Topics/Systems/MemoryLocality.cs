// The same values added up twice: once from an array, once from a linked list. Both walks visit every value
// once, so both are O(n). Memory is read through a small cache that fetches a whole line of neighbouring words at
// a time and gives up the line least recently used. The array's values are neighbours, so one fetch serves
// several of them. A list node can be anywhere, and it also holds the address of the next node, so the list may
// need a fetch for every node. How many depends on where the nodes are, which the input decides.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class MemoryLocality
{
    private const int Value = 0, Next = 1; // the first two words of a node; any others are never read here
    private const int End = -1; // the next address of the last node
    private const int WordsColumn = 0, UsedColumn = 1; // columns of the cache table

    /// <summary>The words the walks can read, and a fully associative cache of `capacity` lines of `line` words
    /// in front.</summary>
    private sealed class Memory
    {
        private readonly Tracer _t;
        private readonly SortedDictionary<int, (int Value, string Text)> _contents; // address -> the word, and how to show it
        private readonly int _line;
        private readonly List<int> _numbers; // the lines that hold anything
        private readonly TracedGrid _grid;
        private readonly TracedGrid _table;
        private readonly HashSet<int> _touched = []; // addresses that already have a mark
        private readonly HashSet<string> _explained = [];
        private readonly int[] _held; // the line in each slot, -1 while it is empty
        private readonly int[] _used; // the read that last used each slot

        public int Reads { get; private set; }
        public int Hits { get; private set; }
        public int Misses { get; private set; }

        public Memory(SortedDictionary<int, (int Value, string Text)> contents, int line, int capacity, Tracer t)
        {
            _t = t;
            _contents = contents;
            _line = line;
            _numbers = contents.Keys.Select(address => address / line).Distinct().ToList();
            _grid = t.Table("memory", _numbers.Select(Span).ToList(), Enumerable.Range(0, line).Select(k => $"+{k}").ToList());
            foreach ((int address, (int _, string text)) in contents)
            {
                _grid.SetText(_numbers.IndexOf(address / line), address % line, text);
            }
            _table = t.Table("cache", Enumerable.Range(0, capacity).Select(s => $"slot {s}").ToList(), ["words", "last use"]);
            _held = Enumerable.Repeat(-1, capacity).ToArray();
            _used = Enumerable.Repeat(-1, capacity).ToArray();
        }

        private string Span(int number) => $"{number * _line}-{number * _line + _line - 1}";

        /// <summary>Begin a walk with an empty cache and the counters at zero.</summary>
        public void Start()
        {
            for (int slot = 0; slot < _held.Length; slot++)
            {
                if (_held[slot] != -1)
                {
                    _held[slot] = -1;
                    _used[slot] = -1;
                    _table.Clear(slot, WordsColumn);
                    _table.Clear(slot, UsedColumn);
                    _table.Mark(slot, WordsColumn, "idle");
                }
            }
            Reads = Hits = Misses = 0;
            _t.Set("reads", 0);
            _t.Set("hits", 0);
            _t.Set("misses", 0);
        }

        /// <summary>Say something the first time it happens.</summary>
        private void Explain(string topic, string text)
        {
            if (_explained.Add(topic))
            {
                _t.Note(text);
            }
        }

        /// <summary>Read one word, through the cache.</summary>
        public int Read(int address)
        {
            int number = address / _line;
            int row = _numbers.IndexOf(number);
            _grid.Get(row, address % _line);
            Reads++;
            _t.Set("reads", Reads);
            _touched.Add(address);
            int slot = Array.IndexOf(_held, number);
            string state;
            if (slot >= 0)
            {
                state = "done";
                Hits++;
                _t.Set("hits", Hits);
                _grid.Mark(row, address % _line, state);
                Explain("hit", $"Word {address} is already in the cache: a hit, with no trip to memory");
            }
            else
            {
                state = "frontier";
                Misses++;
                _t.Set("misses", Misses);
                _grid.Mark(row, address % _line, state);
                Explain("miss", $"Word {address} is not in the cache: a miss. Memory answers with the whole line, " +
                                $"words {Span(number)}");
                slot = Fetch(number, row);
            }
            _used[slot] = Reads;
            _table.Set(slot, UsedColumn, Reads);
            _table.Mark(slot, WordsColumn, state);
            return _contents[address].Value;
        }

        /// <summary>Bring a line into the slot least recently used. Returns the slot.</summary>
        private int Fetch(int number, int row)
        {
            int slot = Array.IndexOf(_used, _used.Min()); // an empty slot has never been used, so it goes first
            if (_held[slot] != -1)
            {
                Explain("full", $"The cache is full: words {Span(_held[slot])}, the least recently used, " +
                                $"make room for {Span(number)}");
            }
            _held[slot] = number;
            _table.SetText(slot, WordsColumn, Span(number));
            for (int k = 0; k < _line; k++)
            {
                if (_touched.Add(number * _line + k))
                {
                    _grid.Mark(row, k, "visited");
                }
            }
            return slot;
        }
    }

    /// <summary>Element i is at start + i, so the address needs no reading.</summary>
    private static int SumArray(Memory memory, int start, int size, TracedPlot chart, Tracer t)
    {
        int total = 0;
        t.Set("sum", total);
        for (int i = 0; i < size; i++)
        {
            t.Set("address", start + i);
            total += memory.Read(start + i);
            t.Set("sum", total);
            chart.Add("array", i + 1, memory.Misses);
        }
        return total;
    }

    /// <summary>Each node must be read to learn where the next one is.</summary>
    private static int SumList(Memory memory, int head, TracedPlot chart, Tracer t)
    {
        int total = 0;
        t.Set("sum", total);
        int visited = 0;
        int node = head;
        while (node != End)
        {
            t.Set("address", node);
            total += memory.Read(node + Value);
            t.Set("sum", total);
            node = memory.Read(node + Next);
            visited++;
            chart.Add("linked list", visited, memory.Misses);
        }
        return total;
    }

    /// <summary>The array from address 0, and node k of the list at address nodes[k].</summary>
    private static SortedDictionary<int, (int Value, string Text)> LayOut(int[] values, int[] nodes, int nodeWords)
    {
        SortedDictionary<int, (int Value, string Text)> contents = [];
        for (int k = 0; k < values.Length; k++)
        {
            int after = k + 1 < nodes.Length ? nodes[k + 1] : End;
            contents[k] = (values[k], $"{values[k]}");
            contents[nodes[k] + Value] = (values[k], $"{values[k]}");
            contents[nodes[k] + Next] = (after, after == End ? "end" : $"→{after}");
            for (int extra = 2; extra < nodeWords; extra++)
            {
                contents[nodes[k] + extra] = (0, "other");
            }
        }
        return contents;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Hit");
        t.Legend("frontier", "Miss");
        t.Legend("visited", "Came with the line");
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        int[] nodes = input.GetProperty("nodes").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        int nodeWords = input.GetProperty("node_words").GetInt32();
        int line = input.GetProperty("line").GetInt32();
        int size = values.Length;
        Memory memory = new(LayOut(values, nodes, nodeWords), line, input.GetProperty("lines").GetInt32(), t);
        TracedPlot chart = t.Plot("misses so far", ["array", "linked list"], "elements visited", "misses");
        chart.Add("array", 0, 0);
        chart.Add("linked list", 0, 0);
        memory.Start();
        t.Note($"Each row of memory is one line: {line} words that are fetched together, named by their addresses. " +
               $"First the array: {size} values side by side from address 0");
        int arraySum = SumArray(memory, 0, size, chart, t);
        int arrayReads = memory.Reads;
        int arrayMisses = memory.Misses;
        memory.Start();
        string unread = nodeWords > 2 ? ", and the walk does not need the rest" : "";
        t.Note($"Now the linked list, with the cache empty again: the same {size} values in nodes of {nodeWords} words. " +
               $"The first word is the value, the second is the address of the next node{unread}. " +
               $"The first node is at {nodes[0]}");
        int listSum = SumList(memory, nodes[0], chart, t);
        t.Note($"Array: sum {arraySum}, reads {arrayReads}, misses {arrayMisses}. " +
               $"Linked list: sum {listSum}, reads {memory.Reads}, misses {memory.Misses}");
    }
}
