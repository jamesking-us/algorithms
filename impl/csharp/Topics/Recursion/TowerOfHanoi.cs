// Tower of Hanoi: move a tower of discs to another peg, one disc at a time, never onto a smaller disc.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class TowerOfHanoi
{
    private static readonly string[] Names = ["A", "B", "C"];

    /// <summary>Move the top discs from source to target, resting discs on spare along the way.</summary>
    public static void Hanoi(TracedPegs pegs, Tracer t, int discs, int source, int target, int spare)
    {
        if (discs == 0) return;
        t.Enter("hanoi", [("discs", discs), ("source", Names[source]), ("target", Names[target])]);
        // Clear the way: everything above the largest of these discs goes to the spare peg.
        Hanoi(pegs, t, discs - 1, source, spare, target);
        pegs.Move(source, target);
        // Bring the smaller discs back on top of it.
        Hanoi(pegs, t, discs - 1, spare, target, source);
        t.Exit();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        int discs = input.GetProperty("discs").GetInt32();
        TracedPegs pegs = t.Pegs("towers", Names, discs);
        Hanoi(pegs, t, discs, 0, 2, 1);
    }
}
