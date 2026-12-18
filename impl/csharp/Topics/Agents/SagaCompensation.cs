// Saga with compensation: an action made of steps in separate systems that share no transaction. Every
// step has a compensating action that undoes it. When a step fails, the steps already done are undone in
// reverse order. A compensation can fail too, or succeed with its reply lost, so it is retried and must
// be safe to run twice. A step with no compensation cannot be taken back, which is why such a step
// belongs at the end. The systems are stand-ins: a step sets a flag, its compensation clears it, and a
// script says which calls fail.
using System.Text.Json;
using Algoviz;

namespace Topics.Agents;

public static class SagaCompensation
{
    private const int State = 0, Effect = 1, Tries = 2; // the columns of the saga's table
    private const int Result = 0; // the column of the log

    /// <summary>A step, the name of its compensation ("" if it has none), and the script of the
    /// compensation's first attempts: "error" fails before doing anything, "lost" undoes the step but
    /// loses the reply.</summary>
    public sealed record Step(string Name, string Undo, List<string> UndoFails);

    /// <summary>Run the steps in order; step `failAt` fails (-1: none does). On a failure, compensate
    /// the steps done so far, last first. Return how the saga ended ("completed", "compensated" or
    /// "inconsistent") and, for every step, whether its effect is in the world (1) or not (0).</summary>
    public static (string Outcome, int[] Effect) RunSaga(TracedGrid saga, TracedGrid log, Tracer t,
        IReadOnlyList<Step> steps, int failAt, int maxTries)
    {
        int n = steps.Count;
        var effect = new int[n];
        int done = 0;
        for (int s = 0; s < n; s++)
        {
            int row = log.AddRow(steps[s].Name);
            if (s == failAt)
            {
                log.SetText(row, Result, "fail");
                log.Mark(row, Result, "rejected");
                saga.SetText(s, State, "fail");
                saga.Mark(s, State, "rejected");
                break;
            }
            effect[s] = 1;
            done++;
            log.SetText(row, Result, "ok");
            saga.SetText(s, State, "done");
            saga.Mark(s, State, "done");
            saga.Set(s, Effect, 1);
        }
        if (done == n)
        {
            return ("completed", effect);
        }
        t.Note($"\"{steps[failAt].Name}\" failed: there is no transaction to roll back, so the {done} "
            + $"{(done == 1 ? "step" : "steps")} already done must be undone one by one, last first");
        bool clean = true;
        for (int s = done - 1; s >= 0; s--)
        {
            Step step = steps[s];
            if (step.Undo == "")
            {
                clean = false;
                saga.SetText(s, State, "kept");
                saga.Mark(s, State, "target");
                t.Note($"\"{step.Name}\" has no compensation: its effect stays although the saga is being undone");
                continue;
            }
            int tries = 0;
            bool undone = false;
            while (!undone && tries < maxTries)
            {
                tries++;
                saga.Set(s, Tries, tries);
                int row = log.AddRow($"undo: {step.Undo}");
                string fate = tries <= step.UndoFails.Count ? step.UndoFails[tries - 1] : "ok";
                if (fate == "error") // the compensation did nothing
                {
                    log.SetText(row, Result, "fail");
                    log.Mark(row, Result, "rejected");
                    continue;
                }
                if (effect[s] == 1)
                {
                    effect[s] = 0;
                    saga.Set(s, Effect, 0);
                }
                if (fate == "lost") // the step is undone, but the saga was not told
                {
                    log.SetText(row, Result, "lost");
                    log.Mark(row, Result, "frontier");
                    t.Note($"\"{step.Undo}\" worked but its reply was lost. The saga cannot tell, so it runs the "
                        + "compensation again: undoing what is already undone must count as success");
                    continue;
                }
                undone = true;
                log.SetText(row, Result, "ok");
                saga.SetText(s, State, "undo");
                saga.Mark(s, State, "visited");
            }
            if (!undone)
            {
                clean = false;
                saga.SetText(s, State, "help");
                saga.Mark(s, State, "rejected");
                t.Note($"\"{step.Undo}\" did not succeed in {maxTries} tries: the saga stops retrying and a person "
                    + "must finish the clean-up");
            }
        }
        return (clean ? "compensated" : "inconsistent", effect);
    }

    public static void Run(JsonElement input, Tracer t)
    {
        t.Legend("done", "Done");
        t.Legend("rejected", "Failed");
        t.Legend("visited", "Compensated");
        t.Legend("frontier", "Reply lost");
        t.Legend("target", "Cannot be undone");
        List<Step> steps = input.GetProperty("steps").EnumerateArray().Select(step => new Step(
            step.GetProperty("name").GetString()!, step.GetProperty("undo").GetString()!,
            step.GetProperty("undo_fails").EnumerateArray().Select(fate => fate.GetString()!).ToList())).ToList();
        List<string> names = steps.Select(step => step.Name).ToList();
        TracedGrid saga = t.Table("saga", names, ["state", "effect", "undo tries"]);
        TracedGrid log = t.Table("log", [], ["result"]);
        var (outcome, effect) = RunSaga(saga, log, t, steps, input.GetProperty("fail_at").GetInt32(),
            input.GetProperty("max_tries").GetInt32());
        if (outcome == "completed")
        {
            t.Note($"All {names.Count} steps succeeded: the saga is complete and nothing had to be undone");
        }
        else if (outcome == "compensated")
        {
            t.Note("Every completed step has been compensated: the systems are back where they started");
        }
        else
        {
            List<string> left = names.Where((_, s) => effect[s] == 1).ToList();
            t.Note("The saga failed and its clean-up is not finished. Still in effect: "
                + (left.Count > 0 ? string.Join(", ", left) : "nothing, but the saga could not confirm it"));
        }
    }
}
