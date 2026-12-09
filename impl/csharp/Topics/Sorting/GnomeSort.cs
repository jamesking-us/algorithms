// Gnome sort: one position that steps forward past values in order and steps back after each swap.
using System.Text.Json;
using Algoviz;

namespace Topics.Sorting;

public static class GnomeSort
{
    public static void Sort(TracedArray a)
    {
        int n = a.Length;
        int pos = 0; // a[0..pos-1] is always sorted
        int furthest = 0; // the furthest the gnome has been: a[furthest] is the value joining the sorted part
        while (pos < n)
        {
            a.Pointer("gnome", pos);
            if (pos > furthest)
            {
                furthest = pos;
                a.Range("prefix", 0, furthest);
            }
            if (pos == 0 || !a.Less(pos, pos - 1))
            {
                pos++; // in order with its left neighbour: step forward
            }
            else
            {
                a.Swap(pos - 1, pos);
                pos--; // out of order: swap, and step back to look at the value again
            }
        }
        a.Pointer("gnome", -1);
        a.Range("prefix", 0, -1);
        for (int i = 0; i < n; i++)
        {
            a.Mark(i, "done");
        }
    }

    public static void Run(JsonElement input, Tracer t) => Sort(t.Array("a", input.GetProperty("values")));
}
