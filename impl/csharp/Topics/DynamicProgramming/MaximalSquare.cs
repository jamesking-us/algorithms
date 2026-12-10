// Maximal square: the largest square of 1s in a 0/1 matrix, from the squares that end one step up and left.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class MaximalSquare
{
    /// <summary>Return the side of a largest all-1 square and the cell at its bottom-right corner.</summary>
    public static (int Side, int Row, int Col) Solve(TracedGrid matrix, Tracer t)
    {
        int rows = matrix.Rows, cols = matrix.Cols;
        var rowLabels = Enumerable.Range(0, rows).Select(r => r.ToString()).ToList();
        var colLabels = Enumerable.Range(0, cols).Select(c => c.ToString()).ToList();
        TracedGrid side = t.Table("side", rowLabels, colLabels);
        int best = 0, bestR = -1, bestC = -1;
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                if (matrix.Get(r, c) == 0)
                {
                    side.Set(r, c, 0); // no square can end on a 0
                    continue;
                }
                if (r == 0 || c == 0)
                {
                    side.Set(r, c, 1); // on the top or left edge only the 1 by 1 square fits
                }
                else
                {
                    int up = side.Get(r - 1, c);
                    int left = side.Get(r, c - 1);
                    int diagonal = side.Get(r - 1, c - 1);
                    // The square ending here is one bigger than the smallest of the three it overlaps.
                    side.Set(r, c, 1 + Math.Min(up, Math.Min(left, diagonal)));
                }
                if (side.Value(r, c) > best)
                {
                    (best, bestR, bestC) = (side.Value(r, c), r, c);
                    t.Set("largest side", best);
                }
            }
        }

        if (best == 0)
        {
            t.Note("The matrix holds no 1: there is no square");
            return (0, -1, -1);
        }
        side.Mark(bestR, bestC, "done");
        for (int r = bestR - best + 1; r <= bestR; r++)
        {
            for (int c = bestC - best + 1; c <= bestC; c++)
            {
                matrix.Mark(r, c, "path");
            }
        }
        return (best, bestR, bestC);
    }

    public static void Run(JsonElement input, Tracer t) => Solve(t.Grid("matrix", input.GetProperty("matrix")), t);
}
