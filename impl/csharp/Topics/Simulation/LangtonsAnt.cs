// Langton's ant: on a white cell turn right, on a black cell turn left; flip the cell and step forward.
//
// Two rules and a board of white cells give a hundred steps of tidy patterns, ten thousand steps
// of apparent chaos, and then a "highway" that the ant builds for ever, repeating every 104 steps.
using System.Text.Json;
using Algoviz;

namespace Topics.Simulation;

public static class LangtonsAnt
{
    private static readonly string[] Headings = ["up", "right", "down", "left"];
    private static readonly int[] Dr = [-1, 0, 1, 0]; // a step in each heading, in the same order
    private static readonly int[] Dc = [0, 1, 0, -1];

    private static string Colour(bool black) => black ? "done" : "idle";

    /// <summary>After steps that were not shown, redraw the cells that changed and the ant. Returns where the ant is drawn.</summary>
    private static int CatchUp(TracedGrid board, Tracer t, bool[] black, bool[] shown, int shownAnt, int ant, int heading, int step)
    {
        for (int cell = 0; cell < board.Size; cell++)
        {
            if (cell != ant && (black[cell] != shown[cell] || cell == shownAnt))
            {
                board.MarkCell(cell, Colour(black[cell]));
                shown[cell] = black[cell];
            }
        }
        if (ant >= 0)
        {
            board.MarkCell(ant, "active");
            t.Set("heading", Headings[heading]);
        }
        t.Set("step", step);
        return ant;
    }

    /// <summary>
    /// Move the ant <paramref name="steps"/> times, or until it walks off the board. Returns the number of steps taken.
    /// The first <paramref name="detailedSteps"/> steps are shown one by one; after that the board is shown every
    /// <paramref name="showEvery"/> steps.
    /// </summary>
    public static int Walk(TracedGrid board, Tracer t, bool[] black, int r, int c, int heading, int steps, int detailedSteps,
        int showEvery)
    {
        int rows = board.Rows, cols = board.Cols;
        board.Mark(r, c, "active");
        t.Set("heading", Headings[heading]);
        bool[] shown = (bool[])black.Clone(); // what is on screen, which lags behind while recording is paused
        int shownAnt = -1;
        bool paused = false;
        int step = 0;
        while (step < steps)
        {
            if (step == detailedSteps)
            {
                t.Note($"Skipping ahead: from here on the board is shown every {showEvery} steps.");
                t.Pause();
                paused = true;
                shown = (bool[])black.Clone();
                shownAnt = board.Cell(r, c);
            }
            int cell = board.Cell(r, c);
            if (black[cell])
            {
                heading = (heading + 3) % 4; // on black, turn left
            }
            else
            {
                heading = (heading + 1) % 4; // on white, turn right
            }
            black[cell] = !black[cell]; // flip the cell
            board.Mark(r, c, Colour(black[cell]));
            r += Dr[heading]; // and step forward
            c += Dc[heading];
            step++;
            if (r < 0 || r >= rows || c < 0 || c >= cols)
            {
                break;
            }
            board.Mark(r, c, "active");
            t.Set("heading", Headings[heading]);
            t.Set("step", step);
            if (paused && step % showEvery == 0 && step < steps)
            {
                t.Resume();
                shownAnt = CatchUp(board, t, black, shown, shownAnt, board.Cell(r, c), heading, step);
                t.Pause();
            }
        }
        bool onBoard = r >= 0 && r < rows && c >= 0 && c < cols;
        if (paused)
        {
            t.Resume();
            CatchUp(board, t, black, shown, shownAnt, onBoard ? board.Cell(r, c) : -1, heading, step);
        }
        else if (!onBoard)
        {
            t.Set("step", step);
        }
        if (!onBoard)
        {
            t.Note($"The ant has walked off the board after {step} steps.");
        }
        return step;
    }

    public static void Run(JsonElement input, Tracer t)
    {
        TracedGrid board = t.Grid("board", input.GetProperty("board"));
        bool[] black = input.GetProperty("board").GetProperty("cells").EnumerateArray()
            .SelectMany(line => line.GetString()!.Select(ch => ch == 'B')).ToArray();
        for (int cell = 0; cell < board.Size; cell++)
        {
            if (black[cell])
            {
                board.MarkCell(cell, "done");
            }
        }
        JsonElement ant = input.GetProperty("ant");
        Walk(board, t, black, ant[0].GetInt32(), ant[1].GetInt32(), Array.IndexOf(Headings, input.GetProperty("heading").GetString()),
            input.GetProperty("steps").GetInt32(), input.GetProperty("detailed_steps").GetInt32(),
            input.GetProperty("show_every").GetInt32());
    }
}
