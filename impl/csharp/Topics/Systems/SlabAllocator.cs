// Slab allocator: memory for small objects of a few fixed sizes. Each size has a cache, and a
// cache takes whole pages, called slabs, each cut into equal slots for its objects. A cache keeps its
// slabs on three lists: full, partial and empty. An allocation uses a partial slab first, then an
// empty one, and only then takes a new page; a free can move a slab from full to partial or from
// partial to empty. Empty slabs stay with their cache, ready for reuse, until a reclaim gives their
// pages back.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class SlabAllocator
{
    private const int Full = 0, Partial = 1, Empty = 2; // the lists of each cache
    private const int Size = 0; // column 0 of the pages table shows which cache owns the page

    private sealed class Slab(int page, int slots)
    {
        public int Page { get; } = page;
        public string?[] Objects { get; } = new string?[slots]; // the object in each slot

        public int InUse => Objects.Count(name => name != null);
        public bool IsFull => Objects.All(name => name != null);
    }

    private readonly int[] _sizes;
    private readonly int _pageSize;
    private readonly Tracer _t;
    private readonly TracedBuckets[] _views; // full, partial and empty slabs
    private readonly TracedGrid _pages;
    private readonly List<Slab>[][] _lists; // cache -> list -> slabs, as on screen
    private readonly int[] _owner; // the cache that owns each page, -1 if it is free
    private readonly Dictionary<string, (Slab Slab, int Slot, int Cache)> _where = new(); // object -> its place

    public SlabAllocator(int[] sizes, int pageSize, int pages, Tracer t)
    {
        _sizes = sizes;
        _pageSize = pageSize;
        _t = t;
        // One row of buckets per kind of list, with a bucket for each cache.
        var sizesShown = sizes.Select(size => size.ToString()).ToList();
        _views = new[] { "full", "partial", "empty" }.Select(kind => t.Buckets($"{kind} slabs", sizes.Length, sizesShown)).ToArray();
        int most = pageSize / sizes[0];
        _pages = t.Table("pages", Enumerable.Range(0, pages).Select(p => $"page {p}").ToList(),
            ["size", .. Enumerable.Range(0, most).Select(s => s.ToString())]);
        _lists = sizes.Select(_ => new[] { new List<Slab>(), new List<Slab>(), new List<Slab>() }).ToArray();
        _owner = Enumerable.Repeat(-1, pages).ToArray();
    }

    /// <summary>Move a slab from one of its cache's lists to the end of another.</summary>
    private void Move(Slab slab, int cache, int source, int target)
    {
        int index = _lists[cache][source].IndexOf(slab);
        _lists[cache][source].RemoveAt(index);
        _views[source].Remove(cache, index);
        _lists[cache][target].Add(slab);
        _views[target].Put(cache, slab.Page, slab.InUse, label: $"p{slab.Page}");
    }

    /// <summary>Update the count of objects in use shown beside a slab on its list.</summary>
    private void ShowCount(Slab slab, int cache, int kind) =>
        _views[kind].SetValue(cache, _lists[cache][kind].IndexOf(slab), slab.InUse);

    /// <summary>Take the lowest free page and cut it into slots for the cache's objects.</summary>
    private Slab? NewSlab(int cache)
    {
        int page = Array.IndexOf(_owner, -1);
        if (page < 0)
        {
            return null;
        }
        _owner[page] = cache;
        var slab = new Slab(page, _pageSize / _sizes[cache]);
        _pages.Set(page, Size, _sizes[cache]);
        for (int slot = 0; slot < slab.Objects.Length; slot++)
        {
            _pages.Mark(page, slot + 1, "frontier"); // a free slot
        }
        _lists[cache][Empty].Add(slab);
        _views[Empty].Put(cache, page, 0, label: $"p{page}");
        return slab;
    }

    /// <summary>Place an object of <paramref name="size"/> bytes in the smallest cache that fits it.</summary>
    public bool Alloc(string name, int size)
    {
        int cache = 0;
        while (cache < _sizes.Length && _sizes[cache] < size)
        {
            cache++;
        }
        if (cache == _sizes.Length)
        {
            _t.Note($"No cache holds objects of {size} bytes: {name} fails");
            return false;
        }
        _t.Set("cache", _sizes[cache]);
        _views[Partial].Probe(cache);
        Slab slab;
        if (_lists[cache][Partial].Count > 0)
        {
            slab = _lists[cache][Partial][0];
        }
        else
        {
            _views[Empty].Probe(cache);
            if (_lists[cache][Empty].Count == 0 && NewSlab(cache) == null)
            {
                _t.Note($"Every page belongs to a slab and the {_sizes[cache]}-byte cache has no free slot: {name} fails");
                return false;
            }
            slab = _lists[cache][Empty][0];
            Move(slab, cache, Empty, Partial);
        }
        int slot = Array.IndexOf(slab.Objects, null);
        slab.Objects[slot] = name;
        _pages.SetText(slab.Page, slot + 1, name);
        _pages.Mark(slab.Page, slot + 1, "done");
        _where[name] = (slab, slot, cache);
        if (slab.IsFull)
        {
            Move(slab, cache, Partial, Full);
        }
        else
        {
            ShowCount(slab, cache, Partial);
        }
        return true;
    }

    /// <summary>Give an object's slot back to its slab. A name that holds no object is ignored.</summary>
    public void Free(string name)
    {
        if (!_where.Remove(name, out var place))
        {
            return;
        }
        var (slab, slot, cache) = place;
        bool wasFull = slab.IsFull;
        slab.Objects[slot] = null;
        _pages.Clear(slab.Page, slot + 1);
        _pages.Mark(slab.Page, slot + 1, "frontier");
        if (wasFull)
        {
            Move(slab, cache, Full, Partial);
        }
        if (slab.InUse == 0)
        {
            Move(slab, cache, Partial, Empty);
        }
        else if (!wasFull)
        {
            ShowCount(slab, cache, Partial);
        }
    }

    /// <summary>Give the pages of every empty slab back. Return how many were freed.</summary>
    public int Reclaim()
    {
        int freed = 0;
        for (int cache = 0; cache < _sizes.Length; cache++)
        {
            _views[Empty].Probe(cache);
            while (_lists[cache][Empty].Count > 0)
            {
                Slab slab = _lists[cache][Empty][0];
                _lists[cache][Empty].RemoveAt(0);
                _views[Empty].Remove(cache, 0);
                _pages.Clear(slab.Page, Size);
                for (int slot = 0; slot < slab.Objects.Length; slot++)
                {
                    _pages.Mark(slab.Page, slot + 1, "idle");
                }
                _owner[slab.Page] = -1;
                freed++;
            }
        }
        _t.Note($"Reclaim: {freed} empty slabs give their pages back");
        return freed;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Free slot");
        t.Legend("done", "In use");
        var allocator = new SlabAllocator(input.GetProperty("sizes").EnumerateArray().Select(e => e.GetInt32()).ToArray(),
            input.GetProperty("page_size").GetInt32(), input.GetProperty("pages").GetInt32(), t);
        foreach (JsonElement op in input.GetProperty("ops").EnumerateArray())
        {
            string kind = op[0].GetString()!;
            if (kind == "alloc")
            {
                allocator.Alloc(op[1].GetString()!, op[2].GetInt32());
            }
            else if (kind == "free")
            {
                allocator.Free(op[1].GetString()!);
            }
            else
            {
                allocator.Reclaim();
            }
        }
    }
}
