// Compressed posting lists: the sorted ids of the documents that contain a word, stored as the
// gaps between them, and those gaps written with variable-byte or Elias-gamma codes. Two lists are
// intersected by merging, or by galloping through the long one when the other is short. Last, the
// first list is split into blocks of 2^b ids and each block stored the cheaper way, as a sorted
// array of offsets or as a bitmap, as Roaring bitmaps do.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class CompressedPostingLists
{
    private const int Id = 0, Gap = 1, Vbyte = 2, Gamma = 3; // the rows of a posting list's table
    private const int Kind = 0, Bits = 1; // the first columns of the containers table; offsets or bitmap bits follow
    private const int Window = 24; // the stream shows only its last bits, so that a long list stays readable

    /// <summary>Variable-byte: seven bits of the number per byte, the eighth says whether another byte follows.</summary>
    public static int VbyteBits(int gap)
    {
        int size = 8;
        while (gap >= 128)
        {
            gap /= 128;
            size += 8;
        }
        return size;
    }

    /// <summary>Elias gamma: the number in binary, after as many 0s as it has digits after the first.</summary>
    public static string GammaCode(int gap)
    {
        string digits = "";
        while (gap > 0)
        {
            digits = (gap % 2).ToString() + digits;
            gap /= 2;
        }
        return new string('0', digits.Length - 1) + digits;
    }

    /// <summary>A table with the ids in its first row; the gaps and their code sizes are filled in by Encode.</summary>
    public static TracedGrid PostingTable(string word, IReadOnlyList<int> ids, Tracer t)
    {
        int?[] empty = new int?[ids.Count];
        int?[] first = ids.Select(id => (int?)id).ToArray();
        return t.Grid(word, JsonSerializer.SerializeToElement(new
        {
            values = new[] { first, empty, empty, empty },
            row_labels = new[] { "id", "gap", "vbyte bits", "gamma bits" },
            col_labels = Enumerable.Range(0, ids.Count).Select(i => i.ToString()).ToArray(),
        }));
    }

    /// <summary>Write each id as its gap from the one before, and size the gap in both codes.</summary>
    public static void Encode(string word, TracedGrid table, TracedText stream, Tracer t)
    {
        stream.Clear();
        int previous = 0;
        int vbyte = 0;
        int gamma = 0;
        for (int i = 0; i < table.Cols; i++)
        {
            int doc = table.Get(Id, i);
            int gap = doc - previous;
            previous = doc;
            table.Set(Gap, i, gap);
            table.Set(Vbyte, i, VbyteBits(gap));
            string code = GammaCode(gap);
            table.Set(Gamma, i, code.Length);
            int overflow = Math.Min(stream.Length, stream.Length + code.Length - Window);
            if (overflow > 0) stream.Remove(0, overflow); // the oldest bits scroll off the front
            stream.Append(code);
            vbyte += VbyteBits(gap);
            gamma += code.Length;
        }
        t.Note($"{word}: {table.Cols} ids take {32 * table.Cols} bits as 32-bit numbers, " +
               $"{vbyte} as variable bytes, {gamma} in Elias gamma");
    }

    /// <summary>Walk both lists together, always advancing the one with the smaller id.</summary>
    public static List<int> Merge(TracedGrid a, TracedGrid b, Tracer t)
    {
        var found = new List<int>();
        int comparisons = 0;
        int i = 0;
        int j = 0;
        while (i < a.Cols && j < b.Cols)
        {
            int x = a.Get(Id, i);
            int y = b.Get(Id, j);
            comparisons++;
            t.Set("comparisons", comparisons);
            if (x == y)
            {
                a.Mark(Id, i, "target");
                b.Mark(Id, j, "target");
                found.Add(x);
                i++;
                j++;
            }
            else if (x < y)
            {
                i++;
            }
            else
            {
                j++;
            }
        }
        t.Note($"Merging: {comparisons} comparisons, at most one per id of the two lists");
        return found;
    }

    /// <summary>For each id of the short list, look ahead in the long one 1, 2, 4, 8 ... places, then binary search.</summary>
    public static List<int> Gallop(TracedGrid longList, TracedGrid shortList, Tracer t)
    {
        var found = new List<int>();
        int probes = 0;
        int lo = 0; // everything in the long list before lo is smaller than the ids still to find
        int n = longList.Cols;
        for (int j = 0; j < shortList.Cols; j++)
        {
            int y = shortList.Get(Id, j);
            int below = lo - 1; // the last position known to hold an id smaller than y
            int step = 1;
            int high = n; // the first position known to hold an id of at least y, or n
            while (lo + step - 1 < n)
            {
                int probe = lo + step - 1;
                probes++;
                longList.Mark(Id, probe, "visited");
                if (longList.Get(Id, probe) >= y)
                {
                    high = probe;
                    break;
                }
                below = probe;
                step *= 2;
            }
            int left = below + 1;
            int right = high;
            while (left < right)
            {
                int middle = (left + right) / 2;
                probes++;
                longList.Mark(Id, middle, "visited");
                if (longList.Get(Id, middle) >= y)
                {
                    right = middle;
                }
                else
                {
                    left = middle + 1;
                }
            }
            t.Set("probes", probes);
            if (left < n && longList.Value(Id, left) == y)
            {
                longList.Mark(Id, left, "target");
                found.Add(y);
                lo = left + 1;
            }
            else
            {
                lo = left;
            }
        }
        t.Note($"Galloping: {probes} probes of the long list");
        return found;
    }

    /// <summary>Split the ids into blocks of 2^b and store each block as an array of offsets or as a bitmap.</summary>
    public static void Containers(string word, TracedGrid table, int blockBits, Tracer t)
    {
        int size = 1 << blockBits;
        var columns = new List<string> { "kind", "bits" };
        for (int offset = 0; offset < size; offset++) columns.Add(offset.ToString());
        TracedGrid store = t.Table($"{word} containers", [], columns);
        int total = 0;
        int i = 0;
        while (i < table.Cols)
        {
            int block = table.Value(Id, i) / size;
            var members = new List<int>();
            while (i < table.Cols && table.Value(Id, i) / size == block)
            {
                members.Add(table.Value(Id, i) % size);
                i++;
            }
            int row = store.AddRow($"{block * size}-{block * size + size - 1}");
            // An array costs b bits per id, a bitmap one bit per possible id: take the smaller.
            if (members.Count * blockBits <= size)
            {
                store.SetText(row, Kind, "array");
                store.Set(row, Bits, members.Count * blockBits);
                for (int k = 0; k < members.Count; k++) store.Set(row, Bits + 1 + k, members[k]);
                total += members.Count * blockBits;
            }
            else
            {
                store.SetText(row, Kind, "bitmap");
                store.Set(row, Bits, size);
                foreach (int offset in members) store.Set(row, Bits + 1 + offset, 1);
                total += size;
            }
        }
        t.Note($"{store.Rows} containers hold the {table.Cols} ids of {word} in {total} bits");
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "In both");
        t.Legend("visited", "Probed");
        JsonElement first = input.GetProperty("lists")[0];
        JsonElement second = input.GetProperty("lists")[1];
        string firstWord = first.GetProperty("word").GetString()!;
        string secondWord = second.GetProperty("word").GetString()!;
        TracedGrid a = PostingTable(firstWord, first.GetProperty("ids").EnumerateArray().Select(v => v.GetInt32()).ToList(), t);
        TracedGrid b = PostingTable(secondWord, second.GetProperty("ids").EnumerateArray().Select(v => v.GetInt32()).ToList(), t);
        TracedText stream = t.Text("gamma stream", "");
        Encode(firstWord, a, stream, t);
        Encode(secondWord, b, stream, t);
        List<int> found = Merge(a, b, t);
        (TracedGrid longList, TracedGrid shortList) = a.Cols >= b.Cols ? (a, b) : (b, a);
        List<int> again = Gallop(longList, shortList, t);
        if (!again.SequenceEqual(found)) throw new InvalidOperationException("galloping and merging disagree");
        t.Set("in both", found.Count > 0 ? string.Join(", ", found) : "none");
        Containers(firstWord, a, input.GetProperty("block_bits").GetInt32(), t);
    }
}
