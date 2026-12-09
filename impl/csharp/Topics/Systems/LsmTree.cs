// Log-structured merge tree: writes go to a small table in memory (the memtable). When it is full
// it is written out, sorted, as a new run (an SSTable) in level 0. When a level has too much in it,
// its runs are merged into the level below, keeping only the newest version of each key. A lookup
// searches the memtable, then the runs from newest to oldest, and stops at the first match.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class LsmTree
{
    private const int Files = 5; // slots for sorted runs: enough for two runs in level 0, the levels below, and a merge's output
    private const int Levels = 3; // level 2 is the bottom

    /// <summary>A key and its value; a null value is a tombstone, which records that the key was deleted.</summary>
    private sealed record Entry(int Key, int? Value);

    private readonly Tracer _t;
    private readonly int _capacity; // entries the memtable holds before it is flushed
    private readonly int _l0Runs; // runs level 0 may hold before it is merged into level 1
    private readonly int _l1Size; // entries level 1 may hold before it is merged into level 2
    private readonly TracedBuckets _tables;
    private readonly List<Entry>[] _entries = new List<Entry>[1 + Files]; // what each table holds, in the order shown
    private readonly List<int>[] _levels = new List<int>[Levels]; // the tables of each level, newest first
    private List<int> _unused = Enumerable.Range(1, Files).ToList();

    public LsmTree(Tracer t, int capacity, int l0Runs, int l1Size)
    {
        _t = t;
        _capacity = capacity;
        _l0Runs = l0Runs;
        _l1Size = l1Size;
        _tables = t.Buckets("tables", 1 + Files, ["mem", .. Enumerable.Range(1, Files).Select(k => $"sst {k}")]);
        for (int table = 0; table <= Files; table++)
        {
            _entries[table] = [];
        }
        for (int level = 0; level < Levels; level++)
        {
            _levels[level] = [];
        }
    }

    /// <summary>Put a key, or with a null value delete it, by writing to the memtable.</summary>
    public void Write(int key, int? value)
    {
        List<Entry> memtable = _entries[0];
        for (int i = 0; i < memtable.Count; i++)
        {
            if (_tables.Key(0, i) == key)
            {
                if (value is int v && memtable[i].Value is not null)
                {
                    _tables.SetValue(0, i, v);
                    memtable[i] = memtable[i] with { Value = v };
                    return;
                }
                _tables.Remove(0, i); // a tombstone replaces a value, or a value a tombstone
                memtable.RemoveAt(i);
                break;
            }
        }
        Add(0, new Entry(key, value));
        if (memtable.Count == _capacity)
        {
            Flush();
        }
    }

    private void Add(int table, Entry entry)
    {
        if (entry.Value is int value)
        {
            _tables.Put(table, entry.Key, value);
        }
        else
        {
            _tables.Put(table, entry.Key, label: $"{entry.Key}: del");
        }
        _entries[table].Add(entry);
    }

    private Entry Take(int table, int i)
    {
        _tables.Remove(table, i);
        Entry entry = _entries[table][i];
        _entries[table].RemoveAt(i);
        return entry;
    }

    /// <summary>Write the full memtable out, in key order, as the newest run of level 0.</summary>
    private void Flush()
    {
        _t.Note("The memtable is full: write it out in key order as a new run in level 0");
        if (_levels[0].Count == _l0Runs)
        {
            _t.Note($"Level 0 already holds {_l0Runs} runs: first merge them into level 1");
            Compact(0);
        }
        int run = _unused[0];
        _unused.RemoveAt(0);
        List<Entry> memtable = _entries[0];
        while (memtable.Count > 0)
        {
            int smallest = 0;
            for (int i = 1; i < memtable.Count; i++)
            {
                if (memtable[i].Key < memtable[smallest].Key)
                {
                    smallest = i;
                }
            }
            Entry entry = Take(0, smallest);
            Add(run, entry);
        }
        _levels[0].Insert(0, run);
        ShowLevels();
    }

    /// <summary>Merge every run of <paramref name="level"/> with the run of the level below into one new run there.</summary>
    private void Compact(int level)
    {
        List<int> inputs = [.. _levels[level], .. _levels[level + 1]]; // newest first
        bool bottom = Enumerable.Range(level + 2, Levels - level - 2).All(deeper => _levels[deeper].Count == 0);
        int output = _unused[0];
        _unused.RemoveAt(0);
        _t.Enter("compact", [("level", level)]);
        Merge(inputs, output, bottom);
        _t.Exit();
        _unused = [.. _unused.Concat(inputs).Order()];
        _levels[level] = [];
        _levels[level + 1] = [output];
        ShowLevels();
        int size = _entries[output].Count;
        if (level + 1 == 1 && size > _l1Size)
        {
            _t.Note($"Level 1 holds {size} entries, more than {_l1Size}: merge it into level 2");
            Compact(1);
        }
    }

    /// <summary>A k-way merge of sorted runs, newest first. For a key in several runs only the newest
    /// version is kept. At the bottom level nothing older remains, so tombstones go too.</summary>
    private void Merge(List<int> inputs, int output, bool bottom)
    {
        while (inputs.Any(run => _entries[run].Count > 0))
        {
            var heads = new List<int?>();
            int best = -1;
            for (int j = 0; j < inputs.Count; j++)
            {
                int run = inputs[j];
                if (_entries[run].Count == 0)
                {
                    heads.Add(null);
                    continue;
                }
                int key = _tables.Key(run, 0);
                heads.Add(key);
                if (best < 0 || key < heads[best])
                {
                    best = j; // on a tie the earlier, newer run wins
                }
            }
            Entry entry = Take(inputs[best], 0);
            for (int j = best + 1; j < inputs.Count; j++)
            {
                if (heads[j] == entry.Key)
                {
                    Take(inputs[j], 0); // an older version of the same key: superseded
                }
            }
            if (entry.Value is not null || !bottom)
            {
                Add(output, entry);
            }
            else
            {
                _t.Note($"The tombstone for {entry.Key} has nothing older below it left to hide: drop it");
            }
        }
    }

    /// <summary>The newest value of a key, or null if it was deleted or never written.</summary>
    public int? Get(int key)
    {
        _t.Set("looking up", key);
        _t.Set("runs searched", 0);
        List<Entry> memtable = _entries[0];
        for (int i = 0; i < memtable.Count; i++)
        {
            if (_tables.Key(0, i) == key)
            {
                return Answer(key, memtable[i].Value, "memtable");
            }
        }
        int searched = 0;
        for (int level = 0; level < Levels; level++)
        {
            foreach (int run in _levels[level])
            {
                _tables.Probe(run);
                searched++;
                _t.Set("runs searched", searched);
                int lo = 0;
                int hi = _entries[run].Count - 1;
                while (lo <= hi)
                {
                    int mid = (lo + hi) / 2;
                    int found = _tables.Key(run, mid);
                    if (found == key)
                    {
                        return Answer(key, _entries[run][mid].Value, $"sst {run}");
                    }
                    if (found < key)
                    {
                        lo = mid + 1;
                    }
                    else
                    {
                        hi = mid - 1;
                    }
                }
            }
        }
        _t.Set("result", "not found");
        return null;
    }

    /// <summary>The first match is the newest version: report it and search no further.</summary>
    private int? Answer(int key, int? value, string where)
    {
        if (value is null)
        {
            _t.Set("result", $"deleted, in {where}");
            _t.Note($"A tombstone for {key} in {where}: the key is deleted, whatever older runs hold");
        }
        else
        {
            _t.Set("result", $"{value}, in {where}");
        }
        return value;
    }

    /// <summary>Which tables make up each level, newest first: what a lookup reads to know where to search.</summary>
    public void ShowLevels()
    {
        var shown = new List<string>();
        for (int level = 0; level < Levels; level++)
        {
            string runs = string.Join(", ", _levels[level].Select(run => $"sst {run}"));
            shown.Add($"L{level}: " + (runs.Length == 0 ? "-" : runs));
        }
        _t.Set("levels", string.Join("  ", shown));
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var tree = new LsmTree(t, input.GetProperty("memtable").GetInt32(), input.GetProperty("level0_runs").GetInt32(),
            input.GetProperty("level1_size").GetInt32());
        tree.ShowLevels();
        foreach (JsonElement step in input.GetProperty("operations").EnumerateArray())
        {
            int key = step[1].GetInt32();
            switch (step[0].GetString())
            {
                case "put":
                    tree.Write(key, step[2].GetInt32());
                    break;
                case "delete":
                    tree.Write(key, null);
                    break;
                case "get":
                    tree.Get(key);
                    break;
            }
        }
    }
}
