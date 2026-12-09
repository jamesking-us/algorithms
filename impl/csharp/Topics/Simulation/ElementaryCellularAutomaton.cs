// Elementary cellular automata: a row of cells, each next state looked up from its three-cell neighbourhood.
//
// A neighbourhood of three cells, each 0 or 1, is one of eight patterns, 111 down to 000. The rule
// number, written in binary, lists the new state for each pattern: bit k is the new state for the
// pattern whose value is k. Every generation is one row, and the rows fill the grid downwards.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class ElementaryCellularAutomaton
{
    private static readonly string[] Patterns = ["111", "110", "101", "100", "011", "010", "001", "000"];

    /// <summary>The rule written out as a table: under each pattern, the state it produces.</summary>
    public static TracedGrid RuleTable(Tracer t, int rule)
    {
        TracedGrid table = t.Table("rule", [$"rule {rule}"], Patterns);
        for (int k = 0; k < 8; k++)
        {
            table.Set(0, k, (rule >> (7 - k)) & 1);
        }
        return table;
    }

    /// <summary>A live cell holds 1 and is coloured; a dead cell is left empty.</summary>
    private static void ShowLive(TracedGrid world, int r, int c)
    {
        world.Set(r, c, 1);
        world.Mark(r, c, "done");
    }

    /// <summary>The state of cell c of the previous row, which is row r - 1 of the grid. Off the ends: 0, or wrap around.</summary>
    private static int CellAbove(TracedGrid world, int[] row, int r, int c, bool wrap)
    {
        int cols = row.Length;
        if (wrap)
        {
            c = (c + cols) % cols;
        }
        else if (c < 0 || c >= cols)
        {
            return 0;
        }
        world.Get(r - 1, c);
        return row[c];
    }

    /// <summary>Compute row r of the grid from row r - 1, which is <paramref name="row"/>.</summary>
    private static int[] NextRow(TracedGrid world, TracedGrid table, int[] row, int r, bool wrap)
    {
        var next = new int[row.Length];
        for (int c = 0; c < row.Length; c++)
        {
            int left = CellAbove(world, row, r, c - 1, wrap);
            int centre = CellAbove(world, row, r, c, wrap);
            int right = CellAbove(world, row, r, c + 1, wrap);
            int pattern = 4 * left + 2 * centre + right;
            next[c] = table.Get(0, 7 - pattern);
            if (next[c] == 1)
            {
                ShowLive(world, r, c);
            }
        }
        return next;
    }

    /// <summary>Fill the grid row by row. Rows after the first <paramref name="detailedRows"/> are computed without showing each lookup.</summary>
    public static List<int[]> Automaton(TracedGrid world, TracedGrid table, Tracer t, int[] first, bool wrap, int detailedRows)
    {
        var rows = new List<int[]> { first };
        for (int c = 0; c < first.Length; c++)
        {
            if (first[c] == 1)
            {
                ShowLive(world, 0, c);
            }
        }
        for (int r = 1; r < world.Rows; r++)
        {
            bool detailed = r <= detailedRows;
            if (r == detailedRows + 1)
            {
                t.Note("Skipping ahead: each further row is worked out the same way, and only its result is shown.");
            }
            if (!detailed)
            {
                t.Pause();
            }
            rows.Add(NextRow(world, table, rows[^1], r, wrap));
            if (!detailed)
            {
                t.Resume();
                for (int c = 0; c < first.Length; c++)
                {
                    if (rows[r][c] == 1)
                    {
                        ShowLive(world, r, c);
                    }
                }
            }
            t.Set("generation", r);
        }
        return rows;
    }

    /// <summary>The live cells drawn as O in the input's first row or, given a seed, each cell live with the given chance.</summary>
    private static int[] FirstRow(JsonElement input, int cols)
    {
        var first = new int[cols];
        if (input.TryGetProperty("seed", out JsonElement seed))
        {
            var prng = new Prng(seed.GetUInt64());
            int percent = input.GetProperty("percent").GetInt32();
            for (int c = 0; c < cols; c++)
            {
                first[c] = prng.NextInt(100) < percent ? 1 : 0;
            }
            return first;
        }
        string line = input.GetProperty("world").GetProperty("cells")[0].GetString()!;
        for (int c = 0; c < cols; c++)
        {
            first[c] = line[c] == 'O' ? 1 : 0;
        }
        return first;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid world = t.Grid("world", input.GetProperty("world"));
        TracedGrid table = RuleTable(t, input.GetProperty("rule").GetInt32());
        Automaton(world, table, t, FirstRow(input, world.Cols), input.GetProperty("wrap").GetBoolean(),
            input.GetProperty("detailed_rows").GetInt32());
    }
}
