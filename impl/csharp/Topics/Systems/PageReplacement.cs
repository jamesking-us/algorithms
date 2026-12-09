// Page replacement: when a page is needed and every frame is full, FIFO evicts the page loaded
// longest ago, LRU the page used longest ago, and the optimal policy the page not needed for the
// longest time to come.
using System.Text.Json;
using Algoviz;

namespace Topics.Systems;

public static class PageReplacement
{
    public static readonly string[] Policies = ["FIFO", "LRU", "optimal"];

    /// <summary>The next position after <paramref name="now"/> at which <paramref name="page"/> is
    /// referenced, or the number of references if never.</summary>
    private static int NextUse(IReadOnlyList<int> references, int now, int page)
    {
        for (int i = now + 1; i < references.Count; i++)
        {
            if (references[i] == page)
            {
                return i;
            }
        }
        return references.Count;
    }

    /// <summary>Serve every reference under one policy. Column i of the table shows the frames after
    /// reference i, with a fault or a hit marked. Return the number of faults.</summary>
    public static int Simulate(string policy, IReadOnlyList<int> references, int frameCount, Tracer t)
    {
        TracedGrid table = t.Table(policy, Enumerable.Range(0, frameCount).Select(f => $"frame {f}").ToList(),
            references.Select(page => page.ToString()).ToList());
        TracedQueue? order = policy == "FIFO" ? t.Queue("FIFO queue") : null; // pages in the order they were loaded
        int[] pages = Enumerable.Repeat(-1, frameCount).ToArray(); // the page in each frame, or -1 for an empty frame
        int[] lastUsed = new int[frameCount]; // for LRU: when each frame's page was last referenced
        int faults = 0;
        for (int now = 0; now < references.Count; now++)
        {
            int page = references[now];
            int frame = Array.IndexOf(pages, page);
            bool hit = frame >= 0;
            if (!hit)
            {
                faults++;
                t.Set($"{policy} faults", faults);
                frame = Array.IndexOf(pages, -1); // an empty frame needs no eviction
                if (frame < 0)
                {
                    frame = Victim(policy, references, now, pages, lastUsed, order, t);
                }
                pages[frame] = page;
                order?.Push(page);
            }
            lastUsed[frame] = now;

            for (int f = 0; f < frameCount; f++) // draw this step's column
            {
                if (pages[f] >= 0)
                {
                    table.Set(f, now, pages[f]);
                }
            }
            table.Mark(frame, now, hit ? "target" : "frontier"); // a hit finds its page; a fault brings one in
        }
        return faults;
    }

    /// <summary>The frame whose page is evicted. Every frame is full.</summary>
    private static int Victim(string policy, IReadOnlyList<int> references, int now, int[] pages, int[] lastUsed,
        TracedQueue? order, Tracer t)
    {
        if (policy == "FIFO")
        {
            int oldest = order!.Pop();
            return Array.IndexOf(pages, oldest);
        }
        int frame = 0;
        if (policy == "LRU")
        {
            for (int f = 1; f < pages.Length; f++)
            {
                if (lastUsed[f] < lastUsed[frame])
                {
                    frame = f;
                }
            }
            t.Note($"Evict page {pages[frame]}: its last use, at reference {lastUsed[frame]}, is the oldest");
            return frame;
        }
        int farthest = NextUse(references, now, pages[0]);
        for (int f = 1; f < pages.Length; f++)
        {
            int upcoming = NextUse(references, now, pages[f]);
            if (upcoming > farthest)
            {
                frame = f;
                farthest = upcoming;
            }
        }
        if (farthest == references.Count)
        {
            t.Note($"Evict page {pages[frame]}: it is never needed again");
        }
        else
        {
            t.Note($"Evict page {pages[frame]}: it is next needed at reference {farthest}, the furthest ahead");
        }
        return frame;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("frontier", "Fault");
        t.Legend("target", "Hit");
        var references = input.GetProperty("references").EnumerateArray().Select(page => page.GetInt32()).ToList();
        int frames = input.GetProperty("frames").GetInt32();
        foreach (string policy in Policies)
        {
            Simulate(policy, references, frames, t);
        }
    }
}
