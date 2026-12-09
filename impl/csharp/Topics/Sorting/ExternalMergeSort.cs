// External merge sort: sort data that does not fit in memory by sorting memory-sized chunks, then merging them.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

/// <summary>
/// The data is on a disk and only memorySize values fit in memory at once.
///
/// A merge takes up to fanIn runs at a time. It keeps the front value of each in memory and
/// uses the slots that are left as an output buffer, so it needs 2 &lt;= fanIn &lt; memorySize.
/// </summary>
public sealed class ExternalMergeSort
{
    /// <summary>The first and last position of a sorted run on a disk.</summary>
    private readonly record struct SortedRun(int First, int Last);

    private readonly Tracer _t;
    private readonly int _n;
    // The data starts on disk A. Each merge pass reads one disk and writes the other.
    private readonly TracedArray[] _disks;
    private readonly TracedArray _memory;
    private readonly int _memorySize;
    private readonly int _fanIn;
    private int _passes;
    private int _reads; // values read from a disk
    private int _writes; // values written to a disk

    public ExternalMergeSort(Tracer t, int[] values, int memorySize, int fanIn)
    {
        _t = t;
        _n = values.Length;
        _disks = [t.Array("disk A", values), t.Array("disk B", new int[_n])];
        _memory = t.Array("memory", new int[memorySize]);
        _memorySize = memorySize;
        _fanIn = fanIn;
        _disks[1].Extent(0, _n);
        _memory.Extent(0, memorySize);
    }

    /// <summary>Sort the data and return which disk it ends up on: 0 for A, 1 for B.</summary>
    public int Sort()
    {
        List<SortedRun> runs = MakeRuns();
        int source = 0;
        while (runs.Count > 1)
        {
            runs = MergePass(source, runs);
            source = 1 - source;
        }
        TracedArray result = _disks[source];
        if (_n > 0)
        {
            result.Range(RunName(0), 0, -1);
        }
        for (int i = 0; i < _n; i++)
        {
            result.Mark(i, "done");
        }
        return source;
    }

    /// <summary>Pass 1: read a memory-load at a time, sort it in memory and write it back as a run.</summary>
    private List<SortedRun> MakeRuns()
    {
        StartPass("read the input one memory-load at a time, sort it, and write it back as a run");
        TracedArray disk = _disks[0];
        var runs = new List<SortedRun>();
        for (int lo = 0; lo < _n; lo += _memorySize)
        {
            int hi = Math.Min(lo + _memorySize, _n) - 1;
            disk.Range("chunk", lo, hi);
            for (int i = lo; i <= hi; i++)
            {
                _memory.Set(i - lo, disk.Get(i));
            }
            _reads += hi - lo + 1;
            ShowIo();
            InsertionSort(_memory, hi - lo + 1);
            for (int i = lo; i <= hi; i++)
            {
                disk.Set(i, _memory.Peek(i - lo));
            }
            _writes += hi - lo + 1;
            ShowIo();
            _memory.Extent(0, _memorySize);
            disk.Range(RunName(runs.Count), lo, hi);
            runs.Add(new SortedRun(lo, hi));
        }
        if (_n > 0)
        {
            disk.Range("chunk", 0, -1);
        }
        return runs;
    }

    /// <summary>
    /// Merge the runs on one disk, fanIn at a time, into longer runs on the other. Return the new runs.
    /// </summary>
    private List<SortedRun> MergePass(int source, List<SortedRun> runs)
    {
        StartPass($"merge the runs {_fanIn} at a time onto {(source == 0 ? "disk B" : "disk A")}");
        TracedArray target = _disks[1 - source];
        var merged = new List<SortedRun>();
        for (int first = 0; first < runs.Count; first += _fanIn)
        {
            int count = Math.Min(_fanIn, runs.Count - first);
            merged.Add(Merge(_disks[source], runs, first, count, target, merged.Count));
        }
        _disks[source].Extent(0, _n); // the old runs are no longer needed: their space is free again
        return merged;
    }

    /// <summary>
    /// Merge runs[first .. first+count-1] of the source into one run at the same positions of the target.
    /// </summary>
    private SortedRun Merge(TracedArray source, List<SortedRun> runs, int first, int count, TracedArray target, int index)
    {
        int start = runs[first].First;
        int end = runs[first + count - 1].Last;
        int capacity = _memorySize - count; // the output buffer is whatever the run fronts leave free
        target.Range(RunName(index), start, end); // where the merged run will be
        _memory.Range("fronts", 0, count - 1);
        _memory.Range("output buffer", count, _memorySize - 1);
        var nextUnread = new int[count];
        for (int r = 0; r < count; r++)
        {
            nextUnread[r] = runs[first + r].First;
        }
        for (int r = 0; r < count; r++) // slot r of memory holds the front value of the r-th of these runs
        {
            ReadFront(source, r, first + r, nextUnread[r], runs[first + r].Last);
            nextUnread[r]++;
        }
        List<int> live = Enumerable.Range(0, count).ToList(); // the runs that still have a front value in memory
        int written = start; // where on the target the next value goes
        int buffered = 0;
        while (live.Count > 0)
        {
            int best = live[0];
            foreach (int r in live.Skip(1))
            {
                if (_memory.Less(r, best)) // strictly smaller, so equal values leave in the order of their runs
                {
                    best = r;
                }
            }
            _memory.Set(count + buffered, _memory.Peek(best));
            buffered++;
            if (nextUnread[best] <= runs[first + best].Last)
            {
                ReadFront(source, best, first + best, nextUnread[best], runs[first + best].Last);
                nextUnread[best]++;
            }
            else
            {
                _memory.Mark(best, "rejected"); // this run is used up
                live.Remove(best);
            }
            if (buffered == capacity || live.Count == 0) // the buffer is full, or nothing more is coming: write it out
            {
                for (int i = 0; i < buffered; i++)
                {
                    target.Set(written + i, _memory.Peek(count + i));
                }
                _memory.Extent(count, _memorySize);
                _writes += buffered;
                ShowIo();
                written += buffered;
                buffered = 0;
            }
        }
        for (int r = 0; r < count; r++)
        {
            _memory.Mark(r, "idle");
        }
        _memory.Range("fronts", 0, -1);
        _memory.Range("output buffer", 0, -1);
        _memory.Extent(0, _memorySize);
        return new SortedRun(start, end);
    }

    /// <summary>
    /// Read the value at `position` of a run into its slot in memory. The run now starts one further on.
    /// </summary>
    private void ReadFront(TracedArray source, int slot, int run, int position, int last)
    {
        _memory.Set(slot, source.Get(position));
        _reads++;
        source.Range(RunName(run), position + 1, last);
    }

    private void StartPass(string what)
    {
        _passes++;
        _t.Set("passes", _passes);
        _t.Note($"Pass {_passes}: {what}");
    }

    private void ShowIo() => _t.Set("disk I/O", $"{_reads} read, {_writes} written");

    /// <summary>Sort a[0..n-1] in memory. Any in-memory sort will do here.</summary>
    private static void InsertionSort(TracedArray a, int n)
    {
        for (int i = 1; i < n; i++)
        {
            int j = i;
            while (j > 0 && a.Less(j, j - 1))
            {
                a.Swap(j - 1, j);
                j--;
            }
        }
    }

    /// <summary>What a run is called on screen: "1st run" is the leftmost on its disk.</summary>
    private static string RunName(int index)
    {
        string[] suffixes = ["st", "nd", "rd"];
        return $"{index + 1}{(index < 3 ? suffixes[index] : "th")} run";
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int[] values = input.GetProperty("values").EnumerateArray().Select(v => v.GetInt32()).ToArray();
        new ExternalMergeSort(t, values, input.GetProperty("memory").GetInt32(), input.GetProperty("fan_in").GetInt32()).Sort();
    }
}
