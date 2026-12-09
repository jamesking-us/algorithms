// Combinations: every way to choose k of n values, by backtracking, skipping branches that cannot reach k.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class Combinations
{
    /// <summary>Return every k-element subset of the values, each in the order the values appear.</summary>
    public static List<int[]> Find(TracedArray a, Tracer t, int k)
    {
        TracedStack chosen = t.Stack("chosen");
        var found = new List<int[]>();
        Choose(a, t, chosen, k, 0, [], found);
        a.Range("candidates", 0, -1);
        return found;
    }

    /// <summary>The values in <paramref name="picked"/> are chosen. Choose the rest from positions start and later.</summary>
    private static void Choose(TracedArray a, Tracer t, TracedStack chosen, int k, int start, List<int> picked,
        List<int[]> found)
    {
        int need = k - picked.Count;
        t.Enter("choose", [("start", start), ("need", need)]);
        if (need == 0)
        {
            found.Add([.. picked]); // k values chosen: one combination
            t.Set("combinations", found.Count);
            t.Set("latest", string.Join(", ", picked));
            t.Exit();
            return;
        }
        int n = a.Length;
        a.Range("candidates", start, n - 1);
        for (int i = start; i < n; i++)
        {
            if (n - i < need)
            {
                // Prune: fewer values are left than are still needed, so no choice from here can succeed.
                a.Range("too few left", i, n - 1);
                a.Range("too few left", 0, -1);
                break;
            }
            int value = a.Get(i);
            picked.Add(value);
            chosen.Push(value);
            a.Mark(i, "path");
            Choose(a, t, chosen, k, i + 1, picked, found);
            a.Range("candidates", start, n - 1);
            picked.RemoveAt(picked.Count - 1); // undo the choice, so the next value takes its place
            chosen.Pop();
            a.Mark(i, "idle");
        }
        t.Exit();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedArray a = t.Array("values", input.GetProperty("values"));
        t.Legend("path", "Chosen");
        Find(a, t, input.GetProperty("k").GetInt32());
    }
}
