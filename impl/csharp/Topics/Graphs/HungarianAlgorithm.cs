// Hungarian algorithm: give each worker one job at the least total cost, by reducing a cost table until enough zeros line up.
using System.Text.Json;
using Algoviz;

namespace Topics.Graphs;

public static class HungarianAlgorithm
{
    /// <summary>Take each row's smallest entry away from the whole row.</summary>
    private static void ReduceRows(TracedGrid table)
    {
        int n = table.Rows;
        for (int r = 0; r < n; r++)
        {
            int smallest = table.Get(r, 0);
            for (int c = 1; c < n; c++)
            {
                int value = table.Get(r, c);
                smallest = Math.Min(smallest, value);
            }
            if (smallest > 0)
            {
                for (int c = 0; c < n; c++)
                {
                    table.Set(r, c, table.Value(r, c) - smallest);
                }
            }
        }
    }

    /// <summary>Take each column's smallest entry away from the whole column.</summary>
    private static void ReduceColumns(TracedGrid table)
    {
        int n = table.Rows;
        for (int c = 0; c < n; c++)
        {
            int smallest = table.Get(0, c);
            for (int r = 1; r < n; r++)
            {
                int value = table.Get(r, c);
                smallest = Math.Min(smallest, value);
            }
            if (smallest > 0)
            {
                for (int r = 0; r < n; r++)
                {
                    table.Set(r, c, table.Value(r, c) - smallest);
                }
            }
        }
    }

    /// <summary>
    /// As many zeros as possible with no two in the same row or column: a largest matching of rows to columns.
    /// Returns the column matched to each row and the row matched to each column, -1 where there is none.
    /// Each row in turn looks for a free column, moving earlier rows to other zeros if it must.
    /// </summary>
    private static (int[] ColOf, int[] RowOf) MatchZeros(TracedGrid table)
    {
        int n = table.Rows;
        int[] colOf = new int[n];
        int[] rowOf = new int[n];
        Array.Fill(colOf, -1);
        Array.Fill(rowOf, -1);

        bool Place(int r, bool[] tried)
        {
            for (int c = 0; c < n; c++)
            {
                if (table.Value(r, c) == 0 && !tried[c])
                {
                    tried[c] = true;
                    if (rowOf[c] == -1 || Place(rowOf[c], tried))
                    {
                        colOf[r] = c;
                        rowOf[c] = r;
                        return true;
                    }
                }
            }
            return false;
        }

        for (int r = 0; r < n; r++)
        {
            Place(r, new bool[n]);
        }
        return (colOf, rowOf);
    }

    /// <summary>
    /// The fewest lines through rows and columns that cover every zero (König's construction).
    /// Start from the rows without a matched zero. From a reached row, every zero leads to its
    /// column; from a reached column, its matched zero leads back to a row. The lines are the
    /// rows not reached and the columns reached: one line through each matched zero.
    /// </summary>
    private static (bool[] CoveredRow, bool[] CoveredCol) CoverZeros(TracedGrid table, int[] colOf, int[] rowOf)
    {
        int n = table.Rows;
        bool[] reachedRow = new bool[n];
        bool[] reachedCol = new bool[n];
        var work = new List<int>();
        for (int r = 0; r < n; r++)
        {
            reachedRow[r] = colOf[r] == -1;
            if (reachedRow[r])
            {
                work.Add(r);
            }
        }
        for (int next = 0; next < work.Count; next++) // the list grows while it is being read
        {
            int r = work[next];
            for (int c = 0; c < n; c++)
            {
                if (table.Value(r, c) == 0 && !reachedCol[c])
                {
                    reachedCol[c] = true;
                    int back = rowOf[c]; // never -1: a free column here would extend the matching
                    reachedRow[back] = true;
                    work.Add(back);
                }
            }
        }
        return (reachedRow.Select(reached => !reached).ToArray(), reachedCol);
    }

    /// <summary>
    /// Return the job given to each worker in a cheapest assignment, and its total cost.
    /// `costs` holds what each worker (row) charges for each job (column). `table` starts as a
    /// copy of it and is reduced in place: an assignment that is cheapest for one is cheapest for the other.
    /// </summary>
    public static (int[] ColOf, int Total) Assign(TracedGrid costs, TracedGrid table, Tracer t)
    {
        int n = table.Rows;
        ReduceRows(table);
        ReduceColumns(table);

        int[] colOf;
        while (true)
        {
            (colOf, int[] rowOf) = MatchZeros(table);
            int matched = 0;
            for (int r = 0; r < n; r++)
            {
                if (colOf[r] != -1)
                {
                    table.Mark(r, colOf[r], "frontier");
                    matched++;
                }
            }
            t.Set("independent zeros", matched);
            if (matched == n)
            {
                break;
            }

            var (coveredRow, coveredCol) = CoverZeros(table, colOf, rowOf);
            t.Note($"{matched} lines cover every zero, fewer than {n}: the zeros cannot yet give everyone a job");
            for (int r = 0; r < n; r++)
            {
                for (int c = 0; c < n; c++)
                {
                    if ((coveredRow[r] || coveredCol[c]) && colOf[r] != c)
                    {
                        table.Mark(r, c, "rejected");
                    }
                }
            }

            int smallest = -1, smallestR = 0, smallestC = 0;
            for (int r = 0; r < n; r++)
            {
                for (int c = 0; c < n; c++)
                {
                    if (!coveredRow[r] && !coveredCol[c])
                    {
                        int value = table.Get(r, c);
                        if (smallest == -1 || value < smallest)
                        {
                            (smallest, smallestR, smallestC) = (value, r, c);
                        }
                    }
                }
            }
            table.Mark(smallestR, smallestC, "pivot");
            t.Set("smallest uncovered", smallest);

            // Take it from every uncovered entry and give it to every entry under two lines.
            for (int r = 0; r < n; r++)
            {
                for (int c = 0; c < n; c++)
                {
                    if (!coveredRow[r] && !coveredCol[c])
                    {
                        table.Set(r, c, table.Value(r, c) - smallest);
                    }
                    else if (coveredRow[r] && coveredCol[c])
                    {
                        table.Set(r, c, table.Value(r, c) + smallest);
                    }
                }
            }
            for (int r = 0; r < n; r++)
            {
                for (int c = 0; c < n; c++)
                {
                    if (coveredRow[r] || coveredCol[c] || (r == smallestR && c == smallestC))
                    {
                        table.Mark(r, c, "idle");
                    }
                }
            }
        }

        int total = 0;
        for (int r = 0; r < n; r++)
        {
            table.Mark(r, colOf[r], "done");
            costs.Mark(r, colOf[r], "done");
            total += costs.Get(r, colOf[r]);
        }
        t.Set("total cost", total);
        return (colOf, total);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid costs = t.Grid("costs", input.GetProperty("costs"));
        TracedGrid table = t.Grid("reduced", input.GetProperty("costs"));
        Assign(costs, table, t);
    }
}
