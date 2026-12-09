// Held-Karp: the shortest round trip through every city, by dynamic programming over sets of cities.
using System.Text.Json;
using Algoviz;

namespace Topics.DynamicProgramming;

public static class HeldKarpTsp
{
    /// <summary>How many cities are in a subset. Bit k of a subset is set when city k is in it.</summary>
    public static int CountCities(int subset)
    {
        int count = 0;
        while (subset > 0)
        {
            count += subset & 1;
            subset >>= 1;
        }
        return count;
    }

    /// <summary>The length of the road from city u to city v.</summary>
    private static int Road(TracedGraph g, int u, int v) => (int)g.Weight(u, v);

    /// <summary>
    /// A short name for a set of cities: their labels run together.
    /// A set of more than three cities is named by the cities it leaves out, after a minus
    /// sign, or is called "all" if it leaves out none: longer names would not fit over a column.
    /// </summary>
    public static string SetLabel(TracedGraph g, int subset)
    {
        string inside = "";
        string outside = "";
        for (int city = 1; city < g.Size; city++)
        {
            if ((subset & (1 << city)) != 0)
            {
                inside += g.Label(city);
            }
            else
            {
                outside += g.Label(city);
            }
        }
        if (CountCities(subset) <= 3)
        {
            return inside;
        }
        return outside.Length > 0 ? "-" + outside : "all";
    }

    /// <summary>
    /// Return the length of a shortest tour that starts and ends at city 0, and the tour itself.
    /// Every pair of cities must be joined by a road, and there must be at least two cities.
    /// </summary>
    public static (int Length, int[] Tour) HeldKarp(TracedGraph g, Tracer t)
    {
        int n = g.Size;
        // Every non-empty set of cities that leaves out the start, smallest sets first.
        var subsets = new List<int>();
        var columnOf = new int[1 << n];
        for (int size = 1; size < n; size++)
        {
            for (int subset = 2; subset < 1 << n; subset += 2)
            {
                if (CountCities(subset) == size)
                {
                    columnOf[subset] = subsets.Count;
                    subsets.Add(subset);
                }
            }
        }

        // The cell for city j and set S holds the length of the shortest path that starts at
        // city 0, visits every city of S and no other, and ends at j, which is in S.
        // City j has row j - 1; the sets are the columns.
        var rowLabels = new List<string>();
        for (int city = 1; city < n; city++)
        {
            rowLabels.Add(g.Label(city));
        }
        var colLabels = new List<string>();
        foreach (int subset in subsets)
        {
            colLabels.Add(SetLabel(g, subset));
        }
        TracedGrid cost = t.Table("cost", rowLabels, colLabels);

        bool quiet = false; // with six cities or more, the candidates for the larger sets are not shown
        foreach (int subset in subsets)
        {
            if (n > 5 && CountCities(subset) == 3 && !quiet)
            {
                quiet = true;
                t.Note("Larger sets are filled in the same way. From here on only the result in each cell is shown");
            }
            for (int last = 1; last < n; last++)
            {
                if ((subset & (1 << last)) == 0)
                {
                    continue;
                }
                int rest = subset ^ (1 << last); // the cities visited before the last one
                if (rest == 0)
                {
                    g.Inspect(0, last);
                    cost.Set(last - 1, columnOf[subset], Road(g, 0, last)); // straight from the start
                    continue;
                }
                if (quiet)
                {
                    t.Pause();
                }
                int shortest = -1;
                for (int before = 1; before < n; before++)
                {
                    if ((rest & (1 << before)) != 0)
                    {
                        int soFar = cost.Get(before - 1, columnOf[rest]);
                        g.Inspect(before, last);
                        int candidate = soFar + Road(g, before, last);
                        if (shortest < 0 || candidate < shortest)
                        {
                            shortest = candidate;
                        }
                    }
                }
                t.Resume();
                cost.Set(last - 1, columnOf[subset], shortest);
            }
        }

        // Close the tour: from the last city of a path through all of them, go back to the start.
        int everything = subsets[^1];
        int bestLength = -1;
        int bestLast = 0;
        for (int last = 1; last < n; last++)
        {
            int soFar = cost.Get(last - 1, columnOf[everything]);
            g.Inspect(last, 0);
            int candidate = soFar + Road(g, last, 0);
            if (bestLength < 0 || candidate < bestLength)
            {
                bestLength = candidate;
                bestLast = last;
            }
        }
        t.Set("tour length", bestLength);

        // Walk back through the table. Each cell on the way was built from one cell of the set
        // without its last city: the first one that gives exactly the cell's value.
        var tour = new int[n + 1];
        g.MarkEdge(bestLast, 0, "path");
        int current = everything;
        int end = bestLast;
        for (int position = n - 1; position > 0; position--)
        {
            tour[position] = end;
            cost.Mark(end - 1, columnOf[current], "path");
            int rest = current ^ (1 << end);
            int previous = 0; // the start, unless a city of the rest leads here
            for (int before = 1; before < n; before++)
            {
                if ((rest & (1 << before)) != 0)
                {
                    int through = cost.Value(before - 1, columnOf[rest]) + Road(g, before, end);
                    if (through == cost.Value(end - 1, columnOf[current]))
                    {
                        previous = before;
                        break;
                    }
                }
            }
            g.MarkEdge(previous, end, "path");
            current = rest;
            end = previous;
        }

        TracedList order = t.List("tour", of: "cities");
        foreach (int city in tour)
        {
            order.Append(city);
        }
        return (bestLength, tour);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        HeldKarp(t.Graph("cities", input.GetProperty("graph")), t);
    }
}
