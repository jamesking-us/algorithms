// Durable execution: a workflow writes the result of every step to a log before it moves on. When the
// process crashes and starts again, the workflow runs from the top, but a step whose result is in the
// log is not run again: its logged result is used, so its side effect happens once. Beside it, the
// same workflow with no log, which repeats everything after a crash. The steps are stand-ins: each
// only counts how often it really ran, and returns a number that differs from run to run.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DurableExecution {
    private DurableExecution() {}

    private static final int RUNS = 0, RESULT = 1, UNDONE = 2; // the columns of a workflow's table
    private static final int LOGGED = 0; // the column of the log

    /** A scripted crash: "before" the step really runs, or "after" its side effect but before its log record. */
    public record Crash(int step, String phase) {}

    /** How often each step really ran, how often it was undone, and the results of the last run. */
    public record Outcome(int[] runs, int[] undone, int[] results) {}

    private static boolean strikes(List<Crash> crashes, int next, int step, String phase) {
        return next < crashes.size() && crashes.get(next).step() == step && crashes.get(next).phase().equals(phase);
    }

    /**
     * Run the steps in order until all are done, restarting from the top after every crash. With a log
     * (not null), a step that is in it is replayed, not run. crashes lists the crash points in the order
     * they strike. With a log, once step rewindAfter is first logged the workflow is rewound to the
     * checkpoint after the first rewindTo steps (-1 for no rewind).
     */
    public static Outcome runWorkflow(Tracer t, List<String> names, TracedGrid table, TracedGrid log, List<Crash> crashes,
            int rewindAfter, int rewindTo) {
        int n = names.size();
        int[] runs = new int[n];
        int[] undone = new int[n];
        int[] results = new int[n];
        int entries = 0; // steps whose results are in the log
        int nextCrash = 0;
        boolean rewound = false;
        int starts = 0;
        while (true) {
            starts++;
            t.set("process starts", starts);
            boolean crashed = false;
            int s = 0;
            while (s < n && !crashed) {
                if (log != null && s < entries) { // replay: take the logged result, do nothing
                    results[s] = log.get(s, LOGGED);
                    table.set(s, RESULT, results[s]);
                    table.mark(s, RESULT, "visited");
                    s++;
                    continue;
                }
                if (strikes(crashes, nextCrash, s, "before")) {
                    nextCrash++;
                    crashed = true;
                    continue;
                }
                runs[s]++; // the side effect happens in the world
                table.set(s, RUNS, runs[s]);
                if (runs[s] - undone[s] > 1) {
                    table.mark(s, RUNS, "rejected");
                }
                results[s] = 100 * (s + 1) + runs[s];
                table.set(s, RESULT, results[s]);
                if (strikes(crashes, nextCrash, s, "after")) {
                    nextCrash++;
                    crashed = true;
                    continue;
                }
                if (log != null) { // the checkpoint: the result is safe before the next step starts
                    if (entries == log.rows()) {
                        log.addRow(names.get(s));
                    }
                    log.set(entries, LOGGED, results[s]);
                    log.mark(entries, LOGGED, "done");
                    entries++;
                    if (s == rewindAfter && !rewound) {
                        rewound = true;
                        t.note("Rewind to the checkpoint after " + (rewindTo > 0 ? names.get(rewindTo - 1) : "the start")
                                + ": the later steps are undone, newest first, and their log records dropped");
                        for (int k = entries - 1; k >= rewindTo; k--) {
                            undone[k]++;
                            results[k] = 0;
                            table.set(k, UNDONE, undone[k]);
                            table.clear(k, RESULT);
                            log.clear(k, LOGGED);
                            log.mark(k, LOGGED, "idle");
                        }
                        entries = rewindTo;
                        s = rewindTo;
                        continue;
                    }
                }
                s++;
            }
            if (!crashed) {
                return new Outcome(runs, undone, results);
            }
            if (log == null) {
                t.note("Crash: the process dies and its memory is lost. Nothing records what was done, so the restart begins again");
            } else if (entries == 0) {
                t.note("Crash: the process dies and its memory is lost. The log is empty, so the restart begins again");
            } else {
                t.note("Crash: the process dies and its memory is lost. The log survives: the restart replays " + entries
                        + (entries == 1 ? " step" : " steps") + " from it");
            }
            for (int k = 0; k < n; k++) { // the results held in memory are gone
                if (results[k] != 0) {
                    results[k] = 0;
                    table.clear(k, RESULT);
                    table.mark(k, RESULT, "idle");
                }
            }
        }
    }

    /** The names of the steps whose side effect happened more than once without being undone. */
    private static String repeated(List<String> names, Outcome outcome) {
        List<String> found = new ArrayList<>();
        for (int s = 0; s < names.size(); s++) {
            if (outcome.runs()[s] - outcome.undone()[s] > 1) {
                found.add(names.get(s));
            }
        }
        return String.join(", ", found);
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Replayed from the log");
        t.legend("done", "Logged");
        t.legend("rejected", "Side effect repeated");
        List<String> names = new ArrayList<>();
        for (Json name : input.get("steps").asList()) {
            names.add(name.asString());
        }
        List<Crash> crashes = new ArrayList<>();
        for (Json crash : input.get("crashes").asList()) {
            crashes.add(new Crash(crash.get(0).asInt(), crash.get(1).asString()));
        }
        TracedGrid plain = t.table("without log", names, List.of("runs", "result"));
        String twice = repeated(names, runWorkflow(t, names, plain, null, crashes, -1, 0));
        if (!twice.isEmpty()) {
            t.note("Without a log, the restart repeated the side effects of: " + twice);
        }
        int rewindAfter = input.get("rewind_after").asInt();
        TracedGrid durable = t.table("with log", names,
                rewindAfter >= 0 ? List.of("runs", "result", "undone") : List.of("runs", "result"));
        TracedGrid log = t.table("log", List.of(), List.of("result"));
        twice = repeated(names, runWorkflow(t, names, durable, log, crashes, rewindAfter, input.get("rewind_to").asInt()));
        if (!twice.isEmpty()) {
            t.note("Even with the log, this ran twice: " + twice
                    + ". The crash fell between its side effect and its log record, so the step must be safe to repeat");
        } else if (rewindAfter < 0) {
            t.note("With the log, every side effect happened exactly once");
        }
    }
}
