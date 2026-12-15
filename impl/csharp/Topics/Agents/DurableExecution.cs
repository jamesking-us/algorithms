// Durable execution: a workflow writes the result of every step to a log before it moves on. When the
// process crashes and starts again, the workflow runs from the top, but a step whose result is in the
// log is not run again: its logged result is used, so its side effect happens once. Beside it, the
// same workflow with no log, which repeats everything after a crash. The steps are stand-ins: each
// only counts how often it really ran, and returns a number that differs from run to run.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class DurableExecution
{
    private const int Runs = 0, Result = 1, Undone = 2; // the columns of a workflow's table
    private const int Logged = 0; // the column of the log

    /// <summary>A scripted crash: "before" the step really runs, or "after" its side effect but before its
    /// log record.</summary>
    public sealed record Crash(int Step, string Phase);

    /// <summary>Run the steps in order until all are done, restarting from the top after every crash. With a
    /// log, a step that is in it is replayed, not run. crashes lists the crash points in the order they
    /// strike. With a log, once step rewindAfter is first logged the workflow is rewound to the checkpoint
    /// after the first rewindTo steps (-1 for no rewind). Return how often each step really ran, how often
    /// it was undone, and the results of the last run.</summary>
    public static (int[] Runs, int[] Undone, int[] Results) RunWorkflow(Tracer t, IReadOnlyList<string> names, TracedGrid table,
        TracedGrid? log, IReadOnlyList<Crash> crashes, int rewindAfter, int rewindTo)
    {
        int n = names.Count;
        int[] runs = new int[n];
        int[] undone = new int[n];
        int[] results = new int[n];
        int entries = 0; // steps whose results are in the log
        int nextCrash = 0;
        bool rewound = false;
        int starts = 0;
        while (true)
        {
            starts++;
            t.Set("process starts", starts);
            bool crashed = false;
            int s = 0;
            while (s < n && !crashed)
            {
                if (log is not null && s < entries) // replay: take the logged result, do nothing
                {
                    results[s] = log.Get(s, Logged);
                    table.Set(s, Result, results[s]);
                    table.Mark(s, Result, "visited");
                    s++;
                    continue;
                }
                if (nextCrash < crashes.Count && crashes[nextCrash] == new Crash(s, "before"))
                {
                    nextCrash++;
                    crashed = true;
                    continue;
                }
                runs[s]++; // the side effect happens in the world
                table.Set(s, Runs, runs[s]);
                if (runs[s] - undone[s] > 1)
                {
                    table.Mark(s, Runs, "rejected");
                }
                results[s] = 100 * (s + 1) + runs[s];
                table.Set(s, Result, results[s]);
                if (nextCrash < crashes.Count && crashes[nextCrash] == new Crash(s, "after"))
                {
                    nextCrash++;
                    crashed = true;
                    continue;
                }
                if (log is not null) // the checkpoint: the result is safe before the next step starts
                {
                    if (entries == log.Rows)
                    {
                        log.AddRow(names[s]);
                    }
                    log.Set(entries, Logged, results[s]);
                    log.Mark(entries, Logged, "done");
                    entries++;
                    if (s == rewindAfter && !rewound)
                    {
                        rewound = true;
                        t.Note($"Rewind to the checkpoint after {(rewindTo > 0 ? names[rewindTo - 1] : "the start")}: the later steps are undone, newest first, and their log records dropped");
                        for (int k = entries - 1; k >= rewindTo; k--)
                        {
                            undone[k]++;
                            results[k] = 0;
                            table.Set(k, Undone, undone[k]);
                            table.Clear(k, Result);
                            log.Clear(k, Logged);
                            log.Mark(k, Logged, "idle");
                        }
                        entries = rewindTo;
                        s = rewindTo;
                        continue;
                    }
                }
                s++;
            }
            if (!crashed)
            {
                return (runs, undone, results);
            }
            if (log is null)
            {
                t.Note("Crash: the process dies and its memory is lost. Nothing records what was done, so the restart begins again");
            }
            else if (entries == 0)
            {
                t.Note("Crash: the process dies and its memory is lost. The log is empty, so the restart begins again");
            }
            else
            {
                t.Note($"Crash: the process dies and its memory is lost. The log survives: the restart replays {entries} {(entries == 1 ? "step" : "steps")} from it");
            }
            for (int k = 0; k < n; k++) // the results held in memory are gone
            {
                if (results[k] != 0)
                {
                    results[k] = 0;
                    table.Clear(k, Result);
                    table.Mark(k, Result, "idle");
                }
            }
        }
    }

    /// <summary>The names of the steps whose side effect happened more than once without being undone.</summary>
    private static string Repeated(IReadOnlyList<string> names, int[] runs, int[] undone) =>
        string.Join(", ", names.Where((_, s) => runs[s] - undone[s] > 1));

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("visited", "Replayed from the log");
        t.Legend("done", "Logged");
        t.Legend("rejected", "Side effect repeated");
        var names = input.GetProperty("steps").EnumerateArray().Select(name => name.GetString()!).ToList();
        var crashes = input.GetProperty("crashes").EnumerateArray()
            .Select(crash => new Crash(crash[0].GetInt32(), crash[1].GetString()!)).ToList();
        TracedGrid plain = t.Table("without log", names, ["runs", "result"]);
        (int[] runs, int[] undone, _) = RunWorkflow(t, names, plain, null, crashes, -1, 0);
        string twice = Repeated(names, runs, undone);
        if (twice != "")
        {
            t.Note($"Without a log, the restart repeated the side effects of: {twice}");
        }
        int rewindAfter = input.GetProperty("rewind_after").GetInt32();
        TracedGrid durable = t.Table("with log", names, rewindAfter >= 0 ? ["runs", "result", "undone"] : ["runs", "result"]);
        TracedGrid log = t.Table("log", [], ["result"]);
        (runs, undone, _) = RunWorkflow(t, names, durable, log, crashes, rewindAfter, input.GetProperty("rewind_to").GetInt32());
        twice = Repeated(names, runs, undone);
        if (twice != "")
        {
            t.Note($"Even with the log, this ran twice: {twice}. The crash fell between its side effect and its log record, so the step must be safe to repeat");
        }
        else if (rewindAfter < 0)
        {
            t.Note("With the log, every side effect happened exactly once");
        }
    }
}
