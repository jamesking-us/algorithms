// Buddy allocator: a heap of 2^k units is handed out in blocks whose sizes are powers of two. A
// request is rounded up to a power of two, and a larger free block is split in halves, called
// buddies, until one half is the right size. When a block is freed and its buddy is free and whole,
// the two merge back into the block they were split from.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class BuddyAllocator
{
    private readonly Tracer _t;
    private readonly int _top; // the heap is one block of 2^top units
    private readonly TracedArray _memory;
    private readonly TracedNodes _tree;
    private readonly TracedBuckets _freeLists;
    private readonly Dictionary<(int Address, int Order), TracedNode> _blocks = []; // the node of each block
    private readonly Dictionary<string, (int Address, int Order, int Units)> _allocated = [];
    private int _wasted;

    public BuddyAllocator(Tracer t, int size)
    {
        _t = t;
        _top = OrderFor(size);
        // The first unit of every block, free or allocated, holds the block's size.
        int[] units = new int[size];
        units[0] = size;
        _memory = t.Array("memory", units);
        _tree = t.Nodes("blocks", "tree");
        _freeLists = t.Buckets("free lists", _top + 1); // list k holds the free blocks of 2^k units
        TracedNode root = NewBlock(0, _top);
        _tree.Pointer("root", root);
        _freeLists.Put(_top, 0, label: "@0");
    }

    /// <summary>The smallest k with 2^k >= units.</summary>
    private static int OrderFor(int units)
    {
        int order = 0;
        while ((1 << order) < units)
        {
            order++;
        }
        return order;
    }

    private TracedNode NewBlock(int address, int order)
    {
        TracedNode node = _tree.Create(1 << order);
        node.Note($"@{address}");
        _blocks[(address, order)] = node;
        return node;
    }

    /// <summary>Give <paramref name="name"/> a block of at least <paramref name="units"/> units.
    /// Return its address, or -1.</summary>
    public int Malloc(string name, int units)
    {
        int order = OrderFor(units);
        int k = order;
        while (k <= _top)
        {
            _freeLists.Probe(k);
            if (_freeLists.Size(k) > 0)
            {
                break;
            }
            k++; // nothing free of this size: look at the next size up
        }
        if (k > _top)
        {
            _t.Note($"No free block has {1 << order} or more units: {name} fails");
            return -1;
        }

        int address = _freeLists.Key(k, 0);
        _freeLists.Remove(k, 0);
        while (k > order)
        {
            // Split: keep the lower half and put its buddy, the upper half, on the free list.
            k--;
            int buddy = address + (1 << k);
            TracedNode parent = _blocks[(address, k + 1)];
            parent.Mark("visited");
            parent.SetLeft(NewBlock(address, k));
            parent.SetRight(NewBlock(buddy, k));
            _memory.Set(address, 1 << k);
            _memory.Set(buddy, 1 << k);
            _freeLists.Put(k, buddy, label: $"@{buddy}");
        }
        _blocks[(address, order)].Mark("done");
        _memory.Range(name, address, address + (1 << order) - 1);
        _allocated[name] = (address, order, units);
        _wasted += (1 << order) - units;
        _t.Set("wasted inside blocks", _wasted);
        return address;
    }

    /// <summary>Return <paramref name="name"/>'s block, merging it with its buddy for as long as the
    /// buddy is free. A name that holds no block is ignored.</summary>
    public void Free(string name)
    {
        if (!_allocated.Remove(name, out var block))
        {
            return;
        }
        var (address, order, units) = block;
        _wasted -= (1 << order) - units;
        _t.Set("wasted inside blocks", _wasted);
        _memory.Range(name, 1, 0);
        _blocks[(address, order)].Mark("idle");
        while (order < _top)
        {
            int buddy = address ^ (1 << order); // the other half of the block this one was split from
            _freeLists.Probe(order);
            int found = -1;
            for (int i = 0; i < _freeLists.Size(order); i++)
            {
                if (_freeLists.Key(order, i) == buddy)
                {
                    found = i;
                    break;
                }
            }
            if (found < 0)
            {
                break; // the buddy is in use, or split: no merge
            }
            _freeLists.Remove(order, found);
            int low = Math.Min(address, buddy);
            _memory.Set(Math.Max(address, buddy), 0); // the upper half's header becomes ordinary space
            _memory.Set(low, 1 << (order + 1));
            _tree.Free(Take(low, order));
            _tree.Free(Take(low + (1 << order), order));
            _blocks[(low, order + 1)].Mark("idle");
            address = low;
            order++;
        }
        _freeLists.Put(order, address, label: $"@{address}");
    }

    private TracedNode Take(int address, int order)
    {
        _blocks.Remove((address, order), out var node);
        return node!;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Allocated");
        t.Legend("visited", "Split");
        var allocator = new BuddyAllocator(t, input.GetProperty("size").GetInt32());
        foreach (JsonElement request in input.GetProperty("requests").EnumerateArray())
        {
            string kind = request[0].GetString()!;
            if (kind == "malloc")
            {
                allocator.Malloc(request[1].GetString()!, request[2].GetInt32());
            }
            else if (kind == "free")
            {
                allocator.Free(request[1].GetString()!);
            }
        }
    }
}
