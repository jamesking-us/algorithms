// Flood fill: paint every cell that can be reached from a start cell, by recursion.
using System.Text.Json;
using Algoviz;

namespace Topics.Recursion;

public static class FloodFill
{
    /// <summary>Return the cells reachable from start, in the order they were painted.</summary>
    public static List<int> Paint(TracedGrid grid, Tracer t, int start)
    {
        bool[] painted = new bool[grid.Size];
        var order = new List<int>();
        Fill(grid, t, start, 1, painted, order);
        t.Set("painted", order.Count);
        return order;
    }

    /// <summary>Paint this cell, then every unpainted cell that can be reached through it.</summary>
    private static void Fill(TracedGrid grid, Tracer t, int cell, int depth, bool[] painted, List<int> order)
    {
        t.Enter("fill", [("r", grid.Row(cell)), ("c", grid.Col(cell))]);
        painted[cell] = true;
        order.Add(cell);
        grid.SetCell(cell, depth); // how many calls are open, this one included
        grid.MarkCell(cell, "active");
        foreach (int neighbor in grid.Neighbors(cell))
        {
            if (!painted[neighbor])
            {
                Fill(grid, t, neighbor, depth + 1, painted, order);
            }
        }
        grid.MarkCell(cell, "done");
        t.Exit();
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid grid = t.Grid("grid", input.GetProperty("grid"));
        JsonElement start = input.GetProperty("start");
        Paint(grid, t, grid.Cell(start[0].GetInt32(), start[1].GetInt32()));
    }
}
