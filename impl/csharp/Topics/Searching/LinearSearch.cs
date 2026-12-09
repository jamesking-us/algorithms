// Linear search: look at every element in turn until the target turns up.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class LinearSearch
{
    /// <summary>Return the index of the first element equal to target, or -1 if there is none.</summary>
    public static int Search(TracedArray a, Tracer t, int target)
    {
        t.Set("target", target);
        for (int i = 0; i < a.Length; i++)
        {
            a.Pointer("i", i);
            if (a.Get(i) == target)
            {
                a.Mark(i, "path");
                return i;
            }
            a.Mark(i, "rejected");
        }
        a.Pointer("i", -1);
        t.Note("Every element was checked: the target is not in the array");
        return -1;
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Array("a", input.GetProperty("values")), t, input.GetProperty("target").GetInt32());
}
