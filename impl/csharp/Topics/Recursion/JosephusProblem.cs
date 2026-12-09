// Josephus problem: n people stand in a circle and every k-th one leaves. Who is left?
//
// First by simulation on a circular linked list, then by the recurrence J(n) = (J(n - 1) + k) mod n.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class JosephusProblem
{
    /// <summary>Seat people 0 to n - 1 in a ring, then go round removing every k-th. Return the survivor's seat.</summary>
    public static int Simulate(TracedNodes people, int n, int k, TracedList removed)
    {
        TracedNode tail = people.Create(0);
        tail.SetNext(tail); // one person alone is a ring
        people.Pointer("tail", tail);
        for (int seat = 1; seat < n; seat++)
        {
            TracedNode person = people.Create(seat);
            person.SetNext(tail.Next);
            tail.SetNext(person);
            tail = person;
            people.Pointer("tail", tail);
        }

        TracedNode prev = tail; // counting starts at the person after prev
        people.Pointer("prev", prev);
        for (int round = 0; round < n - 1; round++)
        {
            for (int step = 0; step < k - 1; step++)
            {
                prev = prev.Next!; // these people count and stay
                people.Pointer("prev", prev);
            }
            TracedNode victim = prev.Next!; // the k-th person leaves
            victim.Mark("rejected");
            int seat = victim.Value();
            removed.Append(seat);
            prev.SetNext(victim.Next);
            if (victim == tail)
            {
                tail = prev;
                people.Pointer("tail", tail);
            }
            people.Free(victim);
        }
        people.Drop("prev");
        tail.Mark("done");
        return tail.Value();
    }

    /// <summary>The survivor's seat in a circle of n, counting seats from where the counting starts.</summary>
    public static int Josephus(TracedGrid survivor, Tracer t, int n, int k)
    {
        t.Enter("josephus", [("n", n), ("k", k)]);
        int position = 0; // with n == 1 the only person survives
        if (n > 1)
        {
            // The first to leave is seat (k - 1) mod n. Counting then starts again k seats on,
            // in a circle of n - 1: the answer for n - 1, shifted by k.
            position = (Josephus(survivor, t, n - 1, k) + k) % n;
        }
        survivor.Set(0, n - 1, position);
        t.Exit();
        return position;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int n = input.GetProperty("n").GetInt32();
        int k = input.GetProperty("k").GetInt32();
        t.Legend("rejected", "Leaving");
        t.Legend("done", "Survivor");
        TracedNodes people = t.Nodes("circle", "list");
        TracedList removed = t.List("removed");
        int seat = Simulate(people, n, k, removed);
        t.Set("simulation", seat);

        var columns = Enumerable.Range(1, n).Select(m => m.ToString()).ToList();
        TracedGrid survivor = t.Table("J", ["J(n)"], columns);
        int position = Josephus(survivor, t, n, k);
        survivor.Mark(0, n - 1, "done");
        t.Set("recurrence", position);
    }
}
