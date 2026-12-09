// Saddleback search: find a value in a matrix whose rows and columns are sorted, from the top-right corner.
using System.Text.Json;
using Algoviz;

namespace Topics.Searching;

public static class SaddlebackSearch
{
    /// <summary>Return (row, column) of target in m, or (-1, -1) if it is absent.</summary>
    /// <remarks>Every row of m rises from left to right and every column rises from top to bottom.</remarks>
    public static (int Row, int Col) Search(TracedGrid m, Tracer t, int target)
    {
        t.Set("target", target);
        int r = 0;
        int c = m.Cols - 1;
        while (r < m.Rows && c >= 0)
        {
            int value = m.Get(r, c);
            if (value == target)
            {
                m.Mark(r, c, "path");
                return (r, c);
            }
            if (value > target)
            {
                // Everything below in this column is larger still: rule the column out.
                for (int below = r; below < m.Rows; below++)
                {
                    m.Mark(below, c, "rejected");
                }
                c--;
            }
            else
            {
                // Everything to the left in this row is smaller still: rule the row out.
                for (int left = c; left >= 0; left--)
                {
                    m.Mark(r, left, "rejected");
                }
                r++;
            }
        }
        t.Note("The search walked off the matrix: the target is not in it");
        return (-1, -1);
    }

    public static void Run(JsonElement input, Tracer t) =>
        Search(t.Grid("matrix", input.GetProperty("matrix")), t, input.GetProperty("target").GetInt32());
}
