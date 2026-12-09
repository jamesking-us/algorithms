// Minimum path sum: the cheapest way across a grid of costs, moving only right or down.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class MinimumPathSum
{
    /// <summary>The labels 0, 1, ..., count - 1.</summary>
    private static List<string> Numbers(int count) => Enumerable.Range(0, count).Select(k => k.ToString()).ToList();

    /// <summary>Return the cells, as numbers, of a cheapest path from the top left corner to the bottom right one.</summary>
    public static List<int> Solve(TracedGrid cost, Tracer t)
    {
        int rows = cost.Rows;
        int cols = cost.Cols;
        TracedGrid total = t.Table("total", Numbers(rows), Numbers(cols));
        // total[r][c]: the cost of the cheapest path from the top left corner to (r, c), both ends included

        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                int here = cost.Get(r, c);
                if (r == 0 && c == 0)
                {
                    total.Set(r, c, here);
                }
                else if (r == 0)
                {
                    int left = total.Get(r, c - 1);
                    total.Set(r, c, left + here); // the top row is reached only from the left
                }
                else if (c == 0)
                {
                    int above = total.Get(r - 1, c);
                    total.Set(r, c, above + here); // the left column is reached only from above
                }
                else
                {
                    int above = total.Get(r - 1, c);
                    int left = total.Get(r, c - 1);
                    total.Set(r, c, Math.Min(above, left) + here);
                }
            }
        }
        t.Set("cheapest", total.Value(rows - 1, cols - 1));

        // Walk back from the bottom right corner, each time to the cheaper of the cells above and to the left.
        var path = new List<int>();
        int row = rows - 1;
        int col = cols - 1;
        while (true)
        {
            total.Mark(row, col, "path");
            cost.Mark(row, col, "path");
            path.Add(cost.Cell(row, col));
            if (row == 0 && col == 0)
            {
                break;
            }
            if (row == 0)
            {
                col--;
            }
            else if (col == 0)
            {
                row--;
            }
            else if (total.Value(row - 1, col) <= total.Value(row, col - 1))
            {
                row--;
            }
            else
            {
                col--;
            }
        }
        path.Reverse();
        return path;
    }

    public static void Run(JsonElement input, Tracer t) => Solve(t.Grid("cost", input.GetProperty("cost")), t);
}
