// Sprague-Grundy theory for a subtraction game: a move takes one of a fixed set of amounts from a
// heap. The Grundy number of a heap is the mex (minimum excluded value) of the Grundy numbers one
// move away, and a sum of heaps is lost for the player to move exactly when the XOR of their Grundy
// numbers is 0.
using System.Text.Json;
using Algoviz;

namespace Topics.GameSearch;

public static class SpragueGrundy
{
    /// <summary>The Grundy number of every heap size from 0 to <paramref name="largest"/>. Row n of
    /// the <c>reached</c> table shows which Grundy numbers the moves from a heap of n reach, and by
    /// which move.</summary>
    public static TracedArray GrundyNumbers(int[] moves, int largest, Tracer t)
    {
        TracedArray grundy = t.Array("grundy", new int[largest + 1]);
        // A heap has at most moves.Length options, so its Grundy number is at most moves.Length.
        var rows = Enumerable.Range(0, largest + 1).Select(n => n.ToString()).ToList();
        var cols = Enumerable.Range(0, moves.Length + 1).Select(g => g.ToString()).ToList();
        TracedGrid reached = t.Table("reached", rows, cols);
        for (int n = 0; n <= largest; n++)
        {
            grundy.Pointer("n", n);
            bool[] seen = new bool[moves.Length + 1];
            foreach (int s in moves)
            {
                if (s <= n)
                {
                    int g = grundy.Get(n - s); // the heap left after taking s
                    if (!seen[g])
                    {
                        seen[g] = true;
                        reached.SetText(n, g, $"-{s}");
                    }
                }
            }
            int mex = 0;
            while (seen[mex])
            {
                mex++;
            }
            reached.Mark(n, mex, "target");
            grundy.Set(n, mex);
            if (mex == 0)
            {
                grundy.Mark(n, "rejected"); // every move from here reaches a heap with Grundy number > 0
            }
        }
        grundy.Pointer("n", -1);
        return grundy;
    }

    /// <summary>XOR the Grundy numbers of the heaps. If the XOR is not 0, make a move that brings it
    /// to 0 and return the heap it was made on; otherwise return -1: every move loses.</summary>
    public static int WinningMove(int[] moves, TracedArray heaps, TracedArray grundy, Tracer t)
    {
        int total = 0;
        for (int i = 0; i < heaps.Length; i++)
        {
            int size = heaps.Get(i);
            int g = grundy.Get(size);
            total ^= g;
            t.Set("XOR", total);
        }
        if (total == 0)
        {
            t.Note("The XOR is 0: whatever the player to move does, the opponent can bring it back to 0. This is lost");
            return -1;
        }
        for (int i = 0; i < heaps.Length; i++)
        {
            int size = heaps.Peek(i);
            int g = grundy.Peek(size);
            int want = g ^ total; // the Grundy number this heap must have to make the XOR 0
            if (want < g) // the mex property guarantees a move to every smaller Grundy number
            {
                foreach (int s in moves)
                {
                    if (s <= size && grundy.Get(size - s) == want)
                    {
                        heaps.Set(i, size - s);
                        heaps.Mark(i, "path");
                        t.Set("XOR", 0);
                        t.Note($"Take {s} from heap {i}: its Grundy number goes from {g} to {want} and the XOR to 0");
                        return i;
                    }
                }
            }
        }
        return -1; // unreachable when the XOR is not 0
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("target", "Mex");
        t.Legend("rejected", "Lost for the mover");
        t.Legend("path", "Winning move");
        int[] moves = input.GetProperty("moves").EnumerateArray().Select(e => e.GetInt32()).ToArray();
        int[] sizes = input.GetProperty("heaps").EnumerateArray().Select(e => e.GetInt32()).ToArray();
        TracedArray heaps = t.Array("heaps", sizes);
        TracedArray grundy = GrundyNumbers(moves, sizes.Max(), t);
        WinningMove(moves, heaps, grundy, t);
    }
}
