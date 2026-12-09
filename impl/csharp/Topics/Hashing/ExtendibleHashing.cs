// Extendible hashing: a directory of 2^g pointers to pages. A full page splits in two, and
// only when the page was the sole target of its pointers does the directory double.
using System.Text.Json;
using Algoviz;

namespace Topics.Hashing;

/// <summary>
/// A set of non-negative integers kept in pages of <c>capacity</c> keys each.
/// The directory has 2^depth slots. Slot s points to the page holding every key whose last
/// <c>depth</c> bits are s. A page with local depth d is shared by the 2^(depth - d) slots that
/// agree with it in their last d bits. The hash of a key is the key itself, so the bits that
/// choose a slot are plain to see.
/// </summary>
public sealed class ExtendibleHashTable
{
    /// <summary>The directory never grows past 2^4 = 16 slots.</summary>
    public const int MaxDepth = 4;
    private const string PageNames = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    private readonly Tracer _t;
    private readonly int _capacity;
    private readonly int[] _local; // the local depth of every page
    private int _used = 2; // pages A and B to start with; the rest are free
    private readonly TracedBuckets _directory;
    private readonly TracedBuckets _pages;

    /// <summary>The global depth: the directory has 2^Depth slots.</summary>
    public int Depth { get; private set; } = 1;

    public ExtendibleHashTable(Tracer t, int capacity, int pages)
    {
        _t = t;
        _capacity = capacity;
        _local = new int[pages];
        _local[0] = 1;
        _local[1] = 1;
        _directory = t.Buckets("directory", 2);
        _pages = t.Buckets("pages", pages, Enumerable.Range(0, pages).Select(Name).ToList());
        for (int slot = 0; slot < 2; slot++)
        {
            _directory.Put(slot, slot, 1, label: Name(slot));
        }
        t.Set("global depth", Depth);
    }

    private static string Name(int page) => PageNames[page].ToString();

    /// <summary>The value in base 2, padded with zeros to at least <c>width</c> digits.</summary>
    public static string Binary(int value, int width)
    {
        string digits = "";
        while (value > 0 || digits.Length < width)
        {
            digits = (value % 2) + digits;
            value /= 2;
        }
        return digits != "" ? digits : "0";
    }

    /// <summary>The directory slot of a key: its last <c>Depth</c> bits.</summary>
    public int SlotOf(int key) => key % (1 << Depth);

    /// <summary>Follow the key's directory slot to its page.</summary>
    private int Locate(int key)
    {
        int slot = SlotOf(key);
        string bits = Depth == 1 ? "bit" : "bits";
        _t.Set("hash", $"{key} = {Binary(key, Depth)}, last {Depth} {bits} {Binary(slot, Depth)} -> slot {slot}");
        _directory.Probe(slot);
        int page = _directory.PeekKey(slot, 0);
        _pages.Probe(page);
        return page;
    }

    /// <summary>Compare the key with every key in the page.</summary>
    private bool FindIn(int page, int key)
    {
        for (int i = 0; i < _pages.Size(page); i++)
        {
            if (_pages.Key(page, i) == key)
            {
                return true;
            }
        }
        return false;
    }

    public bool Contains(int key) => FindIn(Locate(key), key);

    /// <summary>Add a key. Returns false if it was already there or there was no room to split.</summary>
    public bool Add(int key)
    {
        while (true)
        {
            int page = Locate(key);
            if (FindIn(page, key))
            {
                return false;
            }
            if (_pages.Size(page) < _capacity)
            {
                _pages.Put(page, key);
                return true;
            }
            if (!Split(page))
            {
                return false;
            }
        }
    }

    /// <summary>Twice as many slots: slot s + 2^depth points where slot s does.</summary>
    private void Double()
    {
        int old = 1 << Depth;
        var targets = new int[old];
        for (int slot = 0; slot < old; slot++)
        {
            targets[slot] = _directory.PeekKey(slot, 0);
        }
        Depth++;
        _t.Note($"The page's local depth equals the global depth: double the directory to {2 * old} slots");
        _directory.Resize(2 * old);
        for (int slot = 0; slot < 2 * old; slot++)
        {
            int page = targets[slot % old];
            _directory.Put(slot, page, _local[page], label: Name(page));
        }
        _t.Set("global depth", Depth);
    }

    /// <summary>Split a full page in two by one more bit of its keys. Returns false if there is no room.</summary>
    private bool Split(int page)
    {
        if (_local[page] == Depth)
        {
            if (Depth == MaxDepth)
            {
                _t.Note($"Page {Name(page)} is full and the directory may not grow past {1 << MaxDepth} slots");
                return false;
            }
            Double();
        }
        else
        {
            _t.Note($"Page {Name(page)} has local depth {_local[page]}, less than the global depth {Depth}: it splits without the directory growing");
        }
        if (_used == _pages.Count)
        {
            _t.Note($"Page {Name(page)} is full and there is no free page to split it into");
            return false;
        }
        int fresh = _used++;
        int bit = _local[page]; // the bit that now tells the two pages apart
        _local[page] = bit + 1;
        _local[fresh] = bit + 1;
        _t.Note($"Split page {Name(page)}: keys with bit {bit} set move to page {Name(fresh)}, and both have local depth {bit + 1}");
        int i = 0;
        while (i < _pages.Size(page))
        {
            int moving = _pages.Key(page, i);
            if ((moving >> bit) % 2 == 1)
            {
                _pages.Remove(page, i);
                _pages.Put(fresh, moving);
            }
            else
            {
                i++;
            }
        }
        // Of the slots that pointed to the old page, those with the new bit set now point to the new one.
        for (int slot = 0; slot < 1 << Depth; slot++)
        {
            if (_directory.PeekKey(slot, 0) == page)
            {
                if ((slot >> bit) % 2 == 1)
                {
                    _directory.Remove(slot, 0);
                    _directory.Put(slot, fresh, bit + 1, label: Name(fresh));
                }
                else
                {
                    _directory.SetValue(slot, 0, bit + 1);
                }
            }
        }
        return true;
    }
}

public static class ExtendibleHashing
{
    public static void Run(JsonElement input, Tracer t)
    {
        var table = new ExtendibleHashTable(t, input.GetProperty("capacity").GetInt32(), input.GetProperty("pages").GetInt32());
        foreach (JsonElement operation in input.GetProperty("operations").EnumerateArray())
        {
            int key = operation[1].GetInt32();
            switch (operation[0].GetString())
            {
                case "add":
                    table.Add(key);
                    break;
                case "contains":
                    table.Contains(key);
                    break;
            }
        }
    }
}
