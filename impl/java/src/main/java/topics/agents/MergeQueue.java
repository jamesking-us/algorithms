// Merge queue: branches written side by side by different agents are merged into main one at a time.
// The queue takes the branch at its head, rebases it on the current main (a conflict if it changes a
// line that main changed after the branch was cut), runs the tests on the rebased result, and merges
// it or sends it back. The agents and the test suite are stand-ins: a branch is a list of line ranges,
// and its test outcome is given by the input.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedList;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class MergeQueue {
    private MergeQueue() {}

    private static final int BASE = 0, TRIES = 1, STATE = 2; // the columns of the branches table

    /** One range of lines a branch changes, lines counted from 1. */
    public record Change(int file, int lo, int hi) {}

    /** The branches in the order they were merged, and the final state of every branch: "main" or "out". */
    public record Outcome(int[] order, String[] state) {}

    /**
     * Process the queue until it is empty. Branches are numbered from 1; changes.get(b - 1) lists what
     * branch b changes. tests.get(b - 1) is "pass" or "fail" for the branch on its own, and
     * breaksWith.get(b - 1) names a branch whose presence on main makes this branch's tests fail the first
     * time (0 for none). A branch that is sent back returns to the end of the queue once if resubmit is set.
     */
    public static Outcome process(TracedGrid main, TracedGrid board, TracedQueue queue, TracedList merged, Tracer t,
            List<String> files, List<List<Change>> changes, List<String> tests, List<Integer> breaksWith, boolean resubmit) {
        int n = changes.size();
        int version = 0; // the number of merges main has had
        int[] mergedAt = new int[n + 1]; // the version of main each branch made, 0 while it is not merged
        int[] base = new int[n + 1]; // the version of main each branch was cut from
        int[] tries = new int[n + 1];
        String[] state = new String[n];
        Arrays.fill(state, "wait");
        int runs = 0;
        t.set("main version", version);
        for (int b = 1; b <= n; b++) {
            queue.push(b);
            board.set(b - 1, BASE, 0);
            board.setText(b - 1, STATE, "wait");
        }
        while (!queue.isEmpty()) {
            int b = queue.pop();
            tries[b]++;
            board.set(b - 1, TRIES, tries[b]);
            board.mark(b - 1, STATE, "active");
            // Rebase on main: every line the branch changes must be as it was when the branch was cut.
            int clash = 0;
            for (Change change : changes.get(b - 1)) {
                int line = change.lo();
                while (line <= change.hi() && clash == 0) {
                    int owner = main.get(change.file(), line - 1);
                    if (owner != 0 && mergedAt[owner] > base[b]) {
                        clash = owner;
                        t.note("Merge conflict: B" + b + " changes line " + line + " of " + files.get(change.file()) + ", which B"
                                + owner + " changed on main after B" + b + " was cut");
                    }
                    line++;
                }
                if (clash != 0) {
                    break;
                }
            }
            boolean passed = false;
            if (clash == 0) { // the quality gate: the tests run on the branch as rebased, not as written
                runs++;
                t.set("test runs", runs);
                int other = breaksWith.get(b - 1);
                if (!tests.get(b - 1).equals("pass")) {
                    t.note("The tests of B" + b + " fail");
                } else if (other != 0 && mergedAt[other] > 0 && tries[b] == 1) {
                    t.note("B" + b + " passed its tests on its own, but on top of B" + other
                            + " they fail: only testing the rebased result shows it");
                } else {
                    passed = true;
                }
            }
            if (passed) {
                version++;
                mergedAt[b] = version;
                for (Change change : changes.get(b - 1)) {
                    for (int line = change.lo(); line <= change.hi(); line++) {
                        main.set(change.file(), line - 1, b);
                    }
                }
                merged.append(b);
                t.set("main version", version);
                state[b - 1] = "main";
                board.setText(b - 1, STATE, "main");
                board.mark(b - 1, STATE, "done");
            } else if (resubmit && tries[b] == 1) { // back to its agent, which redoes the work on today's main
                base[b] = version;
                board.set(b - 1, BASE, version);
                board.setText(b - 1, STATE, "back");
                board.mark(b - 1, STATE, "frontier");
                queue.push(b);
            } else {
                state[b - 1] = "out";
                board.setText(b - 1, STATE, "out");
                board.mark(b - 1, STATE, "rejected");
            }
        }
        return new Outcome(merged.toArray(), state);
    }

    /** A branch and what it changes, as a row heading: "B2: api.py 4-7". */
    private static String describe(int b, List<Change> changes, List<String> files) {
        List<String> parts = new ArrayList<>();
        for (Change change : changes) {
            parts.add(files.get(change.file()) + " " + change.lo() + "-" + change.hi());
        }
        return "B" + b + ": " + String.join(", ", parts);
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "At the head of the queue");
        t.legend("done", "Merged");
        t.legend("frontier", "Sent back");
        t.legend("rejected", "Dropped");
        List<String> files = new ArrayList<>();
        for (Json file : input.get("files").asList()) {
            files.add(file.asString());
        }
        List<List<Change>> changes = new ArrayList<>();
        List<String> tests = new ArrayList<>();
        List<Integer> breaksWith = new ArrayList<>();
        List<String> headings = new ArrayList<>();
        for (Json branch : input.get("branches").asList()) {
            List<Change> ranges = new ArrayList<>();
            for (Json change : branch.get("changes").asList()) {
                ranges.add(new Change(change.get(0).asInt(), change.get(1).asInt(), change.get(2).asInt()));
            }
            headings.add(describe(changes.size() + 1, ranges, files));
            changes.add(ranges);
            tests.add(branch.get("tests").asString());
            breaksWith.add(branch.get("breaks_with").asInt());
        }
        int n = changes.size();
        List<String> numbers = new ArrayList<>();
        for (int line = 1; line <= input.get("lines").asInt(); line++) {
            numbers.add(Integer.toString(line));
        }
        TracedGrid main = t.table("main", files, numbers);
        TracedGrid board = t.table("branches", headings, List.of("base", "tries", "state"));
        TracedQueue queue = t.queue("queue");
        TracedList merged = t.list("merged");
        Outcome outcome = process(main, board, queue, merged, t, files, changes, tests, breaksWith, input.get("resubmit").asBoolean());
        int turns = 0;
        for (int b = 0; b < n; b++) {
            turns += board.value(b, TRIES);
        }
        t.note(outcome.order().length + " of " + n + " branches are on main, after " + turns + " turns at the head of the queue");
    }
}
