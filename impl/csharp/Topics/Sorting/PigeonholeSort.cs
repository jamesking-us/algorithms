// Pigeonhole sort: one hole for every value in the range, each value dropped into its own hole, then the holes emptied in order.
using System.Globalization;
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class PigeonholeSort
{
    public static void Sort(TracedArray a, Tracer t)
    {
        int n = a.Length;
        if (n == 0)
        {
            return;
        }
        t.Note("Find the smallest and largest values: the range decides how many holes there are");
        int smallest = a.Get(0);
        int largest = smallest;
        for (int i = 1; i < n; i++)
        {
            int v = a.Get(i);
            smallest = Math.Min(smallest, v);
            largest = Math.Max(largest, v);
        }
        t.Set("min", smallest);
        t.Set("max", largest);
        // Hole h is for the value smallest + h, and is headed by that value.
        var values = Enumerable.Range(smallest, largest - smallest + 1).Select(v => v.ToString(CultureInfo.InvariantCulture)).ToList();
        TracedBuckets holes = t.Buckets("holes", largest - smallest + 1, values);

        t.Note("Drop each value into its hole");
        for (int i = 0; i < n; i++)
        {
            int v = a.Get(i);
            int h = v - smallest;
            t.Set("hole", h);
            holes.Put(h, v);
        }
        t.Set("hole", null);

        t.Note("Visit the holes in order and take the values out, first in first out");
        int k = 0;
        for (int h = 0; h < holes.Count; h++)
        {
            holes.Probe(h);
            while (holes.Size(h) > 0)
            {
                int v = holes.PeekKey(h, 0);
                holes.Remove(h, 0);
                a.Set(k, v);
                a.Mark(k, "done");
                k++;
            }
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")), t);
}
