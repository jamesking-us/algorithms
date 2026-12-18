// Saga with compensation: an action made of steps in separate systems that share no transaction. Every
// step has a compensating action that undoes it. When a step fails, the steps already done are undone in
// reverse order. A compensation can fail too, or succeed with its reply lost, so it is retried and must
// be safe to run twice. A step with no compensation cannot be taken back, which is why such a step
// belongs at the end. The systems are stand-ins: a step sets a flag, its compensation clears it, and a
// script says which calls fail.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SagaCompensation {
    private SagaCompensation() {}

    private static final int STATE = 0, EFFECT = 1, TRIES = 2; // the columns of the saga's table
    private static final int RESULT = 0; // the column of the log

    /**
     * A step, the name of its compensation ("" if it has none), and the script of the compensation's
     * first attempts: "error" fails before doing anything, "lost" undoes the step but loses the reply.
     */
    public record Step(String name, String undo, List<String> undoFails) {}

    /**
     * How the saga ended ("completed", "compensated" or "inconsistent") and, for every step, whether
     * its effect is in the world (1) or not (0).
     */
    public record Ended(String outcome, int[] effect) {}

    /**
     * Run the steps in order; step `failAt` fails (-1: none does). On a failure, compensate the steps
     * done so far, last first.
     */
    public static Ended runSaga(TracedGrid saga, TracedGrid log, Tracer t, List<Step> steps, int failAt, int maxTries) {
        int n = steps.size();
        int[] effect = new int[n];
        int done = 0;
        for (int s = 0; s < n; s++) {
            int row = log.addRow(steps.get(s).name());
            if (s == failAt) {
                log.setText(row, RESULT, "fail");
                log.mark(row, RESULT, "rejected");
                saga.setText(s, STATE, "fail");
                saga.mark(s, STATE, "rejected");
                break;
            }
            effect[s] = 1;
            done++;
            log.setText(row, RESULT, "ok");
            saga.setText(s, STATE, "done");
            saga.mark(s, STATE, "done");
            saga.set(s, EFFECT, 1);
        }
        if (done == n) {
            return new Ended("completed", effect);
        }
        t.note("\"" + steps.get(failAt).name() + "\" failed: there is no transaction to roll back, so the " + done
                + (done == 1 ? " step" : " steps") + " already done must be undone one by one, last first");
        boolean clean = true;
        for (int s = done - 1; s >= 0; s--) {
            Step step = steps.get(s);
            if (step.undo().isEmpty()) {
                clean = false;
                saga.setText(s, STATE, "kept");
                saga.mark(s, STATE, "target");
                t.note("\"" + step.name() + "\" has no compensation: its effect stays although the saga is being undone");
                continue;
            }
            int tries = 0;
            boolean undone = false;
            while (!undone && tries < maxTries) {
                tries++;
                saga.set(s, TRIES, tries);
                int row = log.addRow("undo: " + step.undo());
                String fate = tries <= step.undoFails().size() ? step.undoFails().get(tries - 1) : "ok";
                if (fate.equals("error")) { // the compensation did nothing
                    log.setText(row, RESULT, "fail");
                    log.mark(row, RESULT, "rejected");
                    continue;
                }
                if (effect[s] == 1) {
                    effect[s] = 0;
                    saga.set(s, EFFECT, 0);
                }
                if (fate.equals("lost")) { // the step is undone, but the saga was not told
                    log.setText(row, RESULT, "lost");
                    log.mark(row, RESULT, "frontier");
                    t.note("\"" + step.undo() + "\" worked but its reply was lost. The saga cannot tell, so it runs the "
                            + "compensation again: undoing what is already undone must count as success");
                    continue;
                }
                undone = true;
                log.setText(row, RESULT, "ok");
                saga.setText(s, STATE, "undo");
                saga.mark(s, STATE, "visited");
            }
            if (!undone) {
                clean = false;
                saga.setText(s, STATE, "help");
                saga.mark(s, STATE, "rejected");
                t.note("\"" + step.undo() + "\" did not succeed in " + maxTries
                        + " tries: the saga stops retrying and a person must finish the clean-up");
            }
        }
        return new Ended(clean ? "compensated" : "inconsistent", effect);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Done");
        t.legend("rejected", "Failed");
        t.legend("visited", "Compensated");
        t.legend("frontier", "Reply lost");
        t.legend("target", "Cannot be undone");
        List<Step> steps = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (Json item : input.get("steps").asList()) {
            List<String> undoFails = new ArrayList<>();
            for (Json fate : item.get("undo_fails").asList()) {
                undoFails.add(fate.asString());
            }
            steps.add(new Step(item.get("name").asString(), item.get("undo").asString(), undoFails));
            names.add(item.get("name").asString());
        }
        TracedGrid saga = t.table("saga", names, List.of("state", "effect", "undo tries"));
        TracedGrid log = t.table("log", List.of(), List.of("result"));
        Ended ended = runSaga(saga, log, t, steps, input.get("fail_at").asInt(), input.get("max_tries").asInt());
        if (ended.outcome().equals("completed")) {
            t.note("All " + names.size() + " steps succeeded: the saga is complete and nothing had to be undone");
        } else if (ended.outcome().equals("compensated")) {
            t.note("Every completed step has been compensated: the systems are back where they started");
        } else {
            List<String> left = new ArrayList<>();
            for (int s = 0; s < names.size(); s++) {
                if (ended.effect()[s] == 1) {
                    left.add(names.get(s));
                }
            }
            t.note("The saga failed and its clean-up is not finished. Still in effect: "
                    + (left.isEmpty() ? "nothing, but the saga could not confirm it" : String.join(", ", left)));
        }
    }
}
