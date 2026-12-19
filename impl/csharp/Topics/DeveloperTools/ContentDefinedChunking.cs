// Content-defined chunking: cut a stream of bytes into chunks where the content says so, not every
// so many bytes. A rolling hash of the last few bytes is kept as the scan moves along, and a chunk ends
// wherever the low bits of that hash are all zero, subject to a smallest and a largest chunk size. Chunks
// are stored under their hash, so a chunk seen before costs nothing. Insert one byte into the data and
// fixed-size chunks all shift and change; content-defined cuts stay where the bytes that caused them are,
// and only the chunk around the edit is new.
using System.Text.Json;
using Algoviz;

namespace Topics.DeveloperTools;

public static class ContentDefinedChunking
{
    private const int Base = 31; // the rolling hash treats the window as a number written in this base
    private const int Modulus = 65521; // and keeps it below this prime

    /// <summary>32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32
    /// bits.</summary>
    public static uint Fnv1a(string text)
    {
        uint h = 2166136261;
        foreach (char ch in text)
        {
            h ^= ch;
            h = unchecked(h * 16777619); // unsigned arithmetic keeps the low 32 bits
        }
        return h;
    }

    /// <summary>A 32-bit hash folded to 16 bits by xoring its halves, as four hexadecimal
    /// digits.</summary>
    public static string Hex4(uint h)
    {
        int folded = (int)((h >> 16) ^ (h % 65536));
        const string digits = "0123456789abcdef";
        string result = "";
        for (int shift = 12; shift >= 0; shift -= 4)
        {
            result += digits[(folded >> shift) % 16];
        }
        return result;
    }

    /// <summary>End a chunk: data[start..end]. On the strip a bar goes in after it; the strip already
    /// holds one bar for every earlier chunk.</summary>
    private static void Cut(TracedText strip, List<string> chunks, string data, int start, int end)
    {
        strip.Insert(end + chunks.Count, "|");
        chunks.Add(data[start..end]);
    }

    /// <summary>Cut every `size` bytes.</summary>
    public static List<string> FixedSize(string data, int size, TracedText strip)
    {
        List<string> chunks = [];
        int start = 0;
        while (start < data.Length)
        {
            int end = Math.Min(start + size, data.Length);
            Cut(strip, chunks, data, start, end);
            start = end;
        }
        return chunks;
    }

    /// <summary>Cut after each byte at which the hash of the last `window` bytes has no bit of `mask`
    /// set, but never before a chunk has `smallest` bytes, and always when it has `largest`.</summary>
    public static List<string> ContentDefined(string data, int window, int mask, int smallest, int largest,
        TracedText strip, Tracer t)
    {
        List<string> chunks = [];
        int top = 1; // Base to the power window - 1: the weight of the byte that leaves the window
        for (int k = 0; k < window - 1; k++)
        {
            top = top * Base % Modulus;
        }
        int h = 0;
        int start = 0;
        for (int i = 0; i < data.Length; i++)
        {
            if (i >= window) // the oldest byte leaves the window
            {
                h = (h + Modulus - data[i - window] * top % Modulus) % Modulus;
            }
            h = (h * Base + data[i]) % Modulus; // the new byte enters
            strip.Range("window", Math.Max(i - window + 1, start) + chunks.Count, i + chunks.Count);
            t.Set("window hash", h);
            int length = i + 1 - start;
            if (length >= largest || (length >= smallest && (h & mask) == 0) || i + 1 == data.Length)
            {
                Cut(strip, chunks, data, start, i + 1);
                start = i + 1;
            }
        }
        strip.Range("window", 0, -1);
        return chunks;
    }

    /// <summary>Look each chunk up in the store by its hash. Return how many bytes are in chunks the
    /// store does not have, which is what a backup or a transfer of the new version costs.</summary>
    public static int StoreAgain(IReadOnlyList<string> chunks, IReadOnlyList<uint> stored, TracedText strip, Tracer t)
    {
        int newBytes = 0;
        int at = 0; // where the chunk starts on the strip
        foreach (string chunk in chunks)
        {
            uint h = Fnv1a(chunk);
            t.Set("chunk", chunk);
            t.Set("chunk hash", Hex4(h));
            bool known = stored.Contains(h);
            if (!known)
            {
                newBytes += chunk.Length;
            }
            for (int k = 0; k < chunk.Length; k++)
            {
                strip.Mark(at + k, known ? "done" : "target");
            }
            at += chunk.Length + 1;
        }
        return newBytes;
    }

    private static int NewChunks(IReadOnlyList<string> chunks, IReadOnlyList<uint> stored) =>
        chunks.Count(chunk => !stored.Contains(Fnv1a(chunk)));

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Chunk already stored");
        t.Legend("target", "New chunk: has to be stored");
        string before = input.GetProperty("before").GetString()!;
        string after = input.GetProperty("after").GetString()!;
        int size = input.GetProperty("fixed_size").GetInt32();
        int window = input.GetProperty("window").GetInt32();
        int mask = input.GetProperty("mask").GetInt32();
        int smallest = input.GetProperty("min_size").GetInt32();
        int largest = input.GetProperty("max_size").GetInt32();
        bool edited = after != "";
        TracedText fixedBefore = t.Text("fixed, before", before);
        TracedText? fixedAfter = edited ? t.Text("fixed, after", after) : null;
        TracedText contentBefore = t.Text("content, before", before);
        TracedText? contentAfter = edited ? t.Text("content, after", after) : null;

        List<string> chunks = FixedSize(before, size, fixedBefore);
        t.Set("fixed-size chunks", chunks.Count);
        int fixedCost = 0;
        if (fixedAfter is not null)
        {
            List<uint> known = chunks.Select(Fnv1a).ToList();
            List<string> cutAgain = FixedSize(after, size, fixedAfter);
            fixedCost = StoreAgain(cutAgain, known, fixedAfter, t);
            int fixedNew = NewChunks(cutAgain, known);
            t.Note($"Cut every {size} bytes, the store lacks {fixedNew} of the {cutAgain.Count} chunks of the new version: "
                + $"{fixedCost} of its {after.Length} bytes have to be stored again");
        }

        chunks = ContentDefined(before, window, mask, smallest, largest, contentBefore, t);
        t.Set("content-defined chunks", chunks.Count);
        if (contentAfter is null)
        {
            int forced = chunks.Count(chunk => chunk.Length == largest);
            int shortest = chunks.Select(chunk => chunk.Length).DefaultIfEmpty(0).Min();
            int longest = chunks.Select(chunk => chunk.Length).DefaultIfEmpty(0).Max();
            t.Note($"The same {before.Length} bytes cut where the data says so: {chunks.Count} chunks, between "
                + $"{shortest} and {longest} bytes long. Chunks cut only because they reached the largest "
                + $"size allowed, {largest}: {forced}");
            return;
        }
        List<uint> stored = chunks.Select(Fnv1a).ToList();
        List<string> again = ContentDefined(after, window, mask, smallest, largest, contentAfter, t);
        int cost = StoreAgain(again, stored, contentAfter, t);
        int fresh = NewChunks(again, stored);
        t.Note($"Cut by content, the store lacks {fresh} of the {again.Count} chunks: {cost} of {after.Length} bytes have "
            + $"to be stored again, against {fixedCost} with fixed-size chunks");
    }
}
