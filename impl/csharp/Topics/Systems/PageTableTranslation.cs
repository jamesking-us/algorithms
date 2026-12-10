// Address translation with a two-level page table and a TLB. A virtual address splits into a
// directory index, a table index and an offset. The TLB, a small cache of recent translations, is
// checked first; on a miss the hardware walks the tables: the directory entry gives the frame that
// holds a page table, and that table's entry gives the frame that holds the page. An empty entry is a
// page fault: the operating system takes a free frame, fills the entry and the access is retried.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public sealed class PageTableTranslation
{
    private const int Page = 0, Frame = 1, LastUse = 2; // columns of the TLB

    private readonly int _tableBits;
    private readonly int _offsetBits;
    private readonly Tracer _t;
    private readonly TracedText _virtual;
    private readonly TracedGrid _tlb;
    private readonly TracedGrid _directory;
    private readonly TracedGrid _tables;
    private readonly TracedGrid _memory;
    private readonly TracedText _physical;
    // What the tables hold, -1 for an empty entry or slot.
    private readonly int[] _tlbPage;
    private readonly int[] _tlbLast;
    private readonly int[] _dirEntry;
    private readonly int[][] _tableEntry;
    private readonly bool[] _used;
    private int _hits, _misses, _faults;

    /// <summary><paramref name="value"/> written in binary with exactly <paramref name="width"/> digits.</summary>
    private static string Bits(int value, int width) =>
        string.Concat(Enumerable.Range(0, width).Select(k => ((value >> (width - 1 - k)) & 1) == 1 ? '1' : '0'));

    /// <summary>The number of bits needed to number <paramref name="count"/> things.</summary>
    private static int WidthOf(int count)
    {
        int width = 0;
        while ((1 << width) < count)
        {
            width++;
        }
        return width;
    }

    private static List<string> Numbered(int count, string prefix = "") =>
        Enumerable.Range(0, count).Select(k => prefix + k).ToList();

    public PageTableTranslation(int dirBits, int tableBits, int offsetBits, int frames, int tlbSize, Tracer t)
    {
        _tableBits = tableBits;
        _offsetBits = offsetBits;
        int frameBits = WidthOf(frames);
        _t = t;
        int vaWidth = dirBits + tableBits + offsetBits;
        _virtual = t.Text("virtual address", new string('0', vaWidth));
        _virtual.Range("directory", 0, dirBits - 1);
        _virtual.Range("table", dirBits, dirBits + tableBits - 1);
        _virtual.Range("offset", dirBits + tableBits, vaWidth - 1);
        _tlb = t.Table("TLB", Numbered(tlbSize), ["page", "frame", "last use"]);
        _directory = t.Table("directory", Numbered(1 << dirBits), ["table in frame"]);
        _tables = t.Table("page tables", Numbered(1 << dirBits, "dir "), Numbered(1 << tableBits));
        _memory = t.Table("frames", ["holds"], Numbered(frames));
        _physical = t.Text("physical address", new string('0', frameBits + offsetBits));
        _physical.Range("frame", 0, frameBits - 1);
        _physical.Range("offset", frameBits, frameBits + offsetBits - 1);
        _tlbPage = Enumerable.Repeat(-1, tlbSize).ToArray();
        _tlbLast = new int[tlbSize];
        _dirEntry = Enumerable.Repeat(-1, 1 << dirBits).ToArray();
        _tableEntry = Enumerable.Range(0, 1 << dirBits).Select(_ => Enumerable.Repeat(-1, 1 << tableBits).ToArray()).ToArray();
        _used = new bool[frames];
        _used[0] = true; // frame 0 holds the directory
        _memory.SetText(0, 0, "dir");
    }

    /// <summary>The lowest free frame, now holding <paramref name="holds"/>, or -1 if memory is full.</summary>
    private int FreeFrame(string holds)
    {
        for (int f = 0; f < _used.Length; f++)
        {
            if (!_used[f])
            {
                _used[f] = true;
                _memory.SetText(0, f, holds);
                return f;
            }
        }
        return -1;
    }

    private void Fault(string what)
    {
        _faults++;
        _t.Set("page faults", _faults);
        _t.Note(what);
    }

    /// <summary>The physical address of a virtual address, or -1 if memory has run out.</summary>
    public int Translate(int address, int now)
    {
        int offsetMask = (1 << _offsetBits) - 1;
        int page = address >> _offsetBits;
        int d = page >> _tableBits;
        int e = page & ((1 << _tableBits) - 1);
        _t.Set("virtual page", page);
        _virtual.Splice(0, _virtual.Length, Bits(address, _virtual.Length));

        int frame = -1;
        for (int r = 0; r < _tlbPage.Length; r++) // the TLB compares every entry at once; here, one by one
        {
            if (_tlbPage[r] >= 0 && _tlb.Get(r, Page) == page)
            {
                frame = _tlb.Get(r, Frame);
                _tlbLast[r] = now;
                _tlb.Set(r, LastUse, now);
                _hits++;
                _t.Set("TLB hits", _hits);
                break;
            }
        }
        if (frame < 0)
        {
            _misses++;
            _t.Set("TLB misses", _misses);
            frame = Walk(page, d, e);
            if (frame < 0)
            {
                _t.Note("No frame is free: the access fails");
                return -1;
            }
            Remember(page, frame, now);
        }

        int physical = (frame << _offsetBits) | (address & offsetMask);
        _physical.Splice(0, _physical.Length, Bits(physical, _physical.Length));
        return physical;
    }

    /// <summary>Walk the two levels for a page, filling empty entries. Return its frame, or -1.</summary>
    private int Walk(int page, int d, int e)
    {
        if (_dirEntry[d] < 0)
        {
            _directory.Get(d, 0);
            Fault($"Page fault: directory entry {d} is empty, so a frame is found for its page table");
            int tableFrame = FreeFrame($"T{d}");
            if (tableFrame < 0)
            {
                return -1;
            }
            _dirEntry[d] = tableFrame;
            _directory.Set(d, 0, tableFrame);
        }
        else
        {
            _directory.Get(d, 0);
        }
        if (_tableEntry[d][e] < 0)
        {
            _tables.Get(d, e);
            Fault($"Page fault: page {page} is not in memory, so a frame is found for it");
            int frame = FreeFrame($"p{page}");
            if (frame < 0)
            {
                return -1;
            }
            _tableEntry[d][e] = frame;
            _tables.Set(d, e, frame);
            return frame;
        }
        return _tables.Get(d, e);
    }

    /// <summary>Put a translation in the TLB: in an empty entry, or over the least recently used one.</summary>
    private void Remember(int page, int frame, int now)
    {
        int slot = 0;
        for (int r = 0; r < _tlbPage.Length; r++)
        {
            if (_tlbPage[r] < 0)
            {
                slot = r;
                break;
            }
            if (_tlbLast[r] < _tlbLast[slot])
            {
                slot = r;
            }
        }
        _tlbPage[slot] = page;
        _tlbLast[slot] = now;
        _tlb.Set(slot, Page, page);
        _tlb.Set(slot, Frame, frame);
        _tlb.Set(slot, LastUse, now);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        var mmu = new PageTableTranslation(input.GetProperty("dir_bits").GetInt32(), input.GetProperty("table_bits").GetInt32(),
            input.GetProperty("offset_bits").GetInt32(), input.GetProperty("frames").GetInt32(),
            input.GetProperty("tlb").GetInt32(), t);
        int now = 0;
        foreach (JsonElement address in input.GetProperty("accesses").EnumerateArray())
        {
            now++;
            t.Set("access", now);
            if (mmu.Translate(address.GetInt32(), now) < 0)
            {
                break;
            }
        }
    }
}
