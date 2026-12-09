// Free-list allocation: the free blocks of a heap are kept in a list in address order. A request
// takes the first block big enough (first fit), the smallest (best fit) or the largest (worst fit)
// and splits off what it needs; a freed block is merged with free neighbours.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class FreeListAllocation
{
    private readonly Tracer _t;
    private readonly string _fit;
    private readonly TracedArray _memory;
    private readonly TracedNodes _blocks;
    private readonly Dictionary<int, int> _start = []; // node id -> address of the free block it stands for
    private readonly Dictionary<string, (int Address, int Size)> _allocated = [];
    private TracedNode? _head;

    public FreeListAllocation(Tracer t, int size, string fit)
    {
        _t = t;
        _fit = fit;
        // The first unit of every block is its header and holds the block's size.
        int[] units = new int[size];
        units[0] = size;
        _memory = t.Array("memory", units);
        _blocks = t.Nodes("free list", "list");
        _head = NewFreeBlock(0, size);
        _blocks.Pointer("head", _head);
        ShowFreeSpace();
    }

    private TracedNode NewFreeBlock(int address, int size)
    {
        TracedNode node = _blocks.Create(size);
        node.Note($"@{address}");
        _start[node.Id] = address;
        return node;
    }

    /// <summary>Reserve <paramref name="size"/> units for <paramref name="name"/>. Return the address, or -1
    /// if no free block is big enough.</summary>
    public int Malloc(string name, int size)
    {
        TracedNode? prev = null;
        TracedNode? node = _head;
        TracedNode? chosen = null;
        TracedNode? chosenPrev = null;
        while (node is not null)
        {
            _blocks.Pointer("cur", node);
            int block = node.Value();
            if (block >= size)
            {
                if (_fit == "first")
                {
                    (chosen, chosenPrev) = (node, prev);
                    break;
                }
                if (chosen is null || (_fit == "best" && block < chosen.Peek()) || (_fit == "worst" && block > chosen.Peek()))
                {
                    (chosen, chosenPrev) = (node, prev);
                    _blocks.Pointer("choice", chosen);
                }
            }
            prev = node;
            node = node.Next;
        }
        if (_head is not null)
        {
            _blocks.Drop("cur");
        }
        if (chosen is not null && _fit != "first")
        {
            _blocks.Drop("choice");
        }
        if (chosen is null)
        {
            _t.Note($"No free block holds {size} units, although {TotalFree()} units are free: {name} fails");
            return -1;
        }

        int address = _start[chosen.Id];
        int left = chosen.Peek() - size;
        if (left == 0)
        {
            // An exact fit: the whole block leaves the free list.
            if (chosenPrev is null)
            {
                _head = chosen.Next;
                _blocks.Pointer("head", _head);
            }
            else
            {
                chosenPrev.SetNext(chosen.Next);
            }
            _blocks.Free(chosen);
        }
        else
        {
            // Split: the front is handed out and the rest stays free.
            chosen.SetValue(left);
            _start[chosen.Id] = address + size;
            chosen.Note($"@{address + size}");
            _memory.Set(address + size, left);
        }
        _memory.Set(address, size);
        _memory.Range(name, address, address + size - 1);
        _allocated[name] = (address, size);
        ShowFreeSpace();
        return address;
    }

    /// <summary>Return <paramref name="name"/>'s block to the free list, merging it with a free block on
    /// either side. A name that holds no block (its malloc failed) is ignored.</summary>
    public void Free(string name)
    {
        if (!_allocated.Remove(name, out var taken))
        {
            return;
        }
        var (address, size) = taken;
        _memory.Range(name, 1, 0);
        // Find its place in address order: after prev, before node.
        TracedNode? prev = null;
        TracedNode? node = _head;
        while (node is not null && _start[node.Id] < address)
        {
            _blocks.Pointer("cur", node);
            prev = node;
            node = node.Next;
        }
        if (prev is not null)
        {
            _blocks.Drop("cur");
        }
        TracedNode block = NewFreeBlock(address, size);
        block.SetNext(node);
        if (prev is null)
        {
            _head = block;
            _blocks.Pointer("head", _head);
        }
        else
        {
            prev.SetNext(block);
        }

        if (node is not null && address + size == _start[node.Id])
        {
            // The block after is free too: absorb it.
            int following = node.Value();
            block.SetValue(size + following);
            _memory.Set(address, size + following);
            _memory.Set(address + size, 0); // its header is now ordinary space
            block.SetNext(node.Next);
            _blocks.Free(node);
        }
        if (prev is not null && _start[prev.Id] + prev.Peek() == address)
        {
            // The block before is free too: it absorbs this one.
            int preceding = prev.Value();
            int merged = preceding + block.Peek();
            prev.SetValue(merged);
            _memory.Set(_start[prev.Id], merged);
            _memory.Set(address, 0);
            prev.SetNext(block.Next);
            _blocks.Free(block);
        }
        ShowFreeSpace();
    }

    public int TotalFree()
    {
        int total = 0;
        for (TracedNode? node = _head; node is not null; node = node.Next)
        {
            total += node.Peek();
        }
        return total;
    }

    public int LargestFree()
    {
        int largest = 0;
        for (TracedNode? node = _head; node is not null; node = node.Next)
        {
            largest = Math.Max(largest, node.Peek());
        }
        return largest;
    }

    /// <summary>Fragmentation at a glance: all the free space, and the most of it one request can get.</summary>
    private void ShowFreeSpace()
    {
        _t.Set("total free", TotalFree());
        _t.Set("largest free block", LargestFree());
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var allocator = new FreeListAllocation(t, input.GetProperty("size").GetInt32(), input.GetProperty("fit").GetString()!);
        foreach (JsonElement request in input.GetProperty("requests").EnumerateArray())
        {
            switch (request[0].GetString())
            {
                case "malloc":
                    allocator.Malloc(request[1].GetString()!, request[2].GetInt32());
                    break;
                case "free":
                    allocator.Free(request[1].GetString()!);
                    break;
            }
        }
    }
}
