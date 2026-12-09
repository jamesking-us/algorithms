// Boyer-Moore majority vote: one candidate and one counter find the value held by more than half.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class BoyerMooreMajorityVote
{
    /// <summary>Return the value that fills more than half of a, or -1 if there is none. Values are &gt;= 0.</summary>
    public static int Majority(TracedArray a, Tracer t)
    {
        // Pass 1: each value votes for the candidate or against it; a new candidate starts at zero votes.
        int candidate = -1;
        int count = 0;
        int held = -1;
        for (int i = 0; i < a.Length; i++)
        {
            a.Pointer("i", i);
            int value = a.Get(i);
            if (count == 0)
            {
                if (held >= 0)
                {
                    a.Mark(held, "idle");
                }
                candidate = value;
                held = i;
                a.Mark(held, "pivot");
                t.Set("candidate", candidate);
            }
            if (value == candidate)
            {
                count++;
            }
            else
            {
                count--;
            }
            t.Set("count", count);
        }
        a.Pointer("i", -1);

        // Pass 2: the survivor is the only possible majority. Count it to be sure.
        int occurrences = 0;
        for (int i = 0; i < a.Length; i++)
        {
            a.Pointer("i", i);
            if (a.Get(i) == candidate)
            {
                occurrences++;
                a.Mark(i, "target");
                t.Set("occurrences", occurrences);
            }
            else
            {
                a.Mark(i, "rejected");
            }
        }
        a.Pointer("i", -1);
        if (2 * occurrences > a.Length)
        {
            t.Set("majority", candidate);
            return candidate;
        }
        t.Note("The candidate fills only half or less: there is no majority");
        return -1;
    }

    public static void Run(JsonElement input, Tracer t) => Majority(t.Array("a", input.GetProperty("values")), t);
}
