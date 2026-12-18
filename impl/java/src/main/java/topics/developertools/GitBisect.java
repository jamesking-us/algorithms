// Bisecting a commit history: a test passed on an old commit and fails on the newest one, so some commit
// in between broke it. Binary search finds it: test the commit in the middle of the range still in doubt,
// and whichever way it goes, half of the range is settled. Commits that cannot be tested are skipped, and
// the answer is then a range. The test is a stand-in: a rule that fails from the breaking commit on.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class GitBisect {
    private GitBisect() {}

    private static final int VERDICT = 0; // the rows of the history: what the test said, and which test it was
    private static final int ORDER = 1;

    /** Where a search ended: the first bad commit is one of good + 1 .. bad. */
    public record Outcome(int good, int bad, int tests) {}

    private static boolean contains(int[] commits, int commit) {
        for (int c : commits) {
            if (c == commit) {
                return true;
            }
        }
        return false;
    }

    /**
     * Stand-in for checking out a commit and running the test: "pass", "fail", or "skip" when the commit
     * does not build. On a commit listed as flaky the test gives the wrong verdict.
     */
    public static String runTest(int commit, int firstBad, int[] untestable, int[] flaky) {
        if (contains(untestable, commit)) {
            return "skip";
        }
        boolean broken = commit >= firstBad;
        if (contains(flaky, commit)) {
            broken = !broken;
        }
        return broken ? "fail" : "pass";
    }

    /**
     * The commit to test next: the one nearest the middle of the range that has not been skipped, or -1 if
     * every commit strictly between `good` and `bad` has been.
     */
    public static int pick(int good, int bad, boolean[] skipped) {
        int middle = (good + bad) / 2;
        for (int step = 0; step < bad - good; step++) {
            for (int commit : new int[] {middle - step, middle + step}) {
                if (good < commit && commit < bad && !skipped[commit]) {
                    return commit;
                }
            }
        }
        return -1;
    }

    /** Search between commit 0, known to be good, and the last commit, known to be bad. */
    public static Outcome bisect(TracedGrid history, int commits, int firstBad, int[] untestable, int[] flaky,
            Tracer t) {
        int good = 0;
        int bad = commits - 1;
        boolean[] skipped = new boolean[commits];
        int tests = 0;
        history.setText(VERDICT, good, "pass");
        history.mark(VERDICT, good, "done");
        history.setText(VERDICT, bad, "fail");
        history.mark(VERDICT, bad, "path");
        t.set("in doubt", bad - good);
        while (true) {
            int commit = pick(good, bad, skipped);
            if (commit == -1) {
                break;
            }
            history.mark(VERDICT, commit, "active");
            String verdict = runTest(commit, firstBad, untestable, flaky);
            tests++;
            t.set("tests run", tests);
            history.set(ORDER, commit, tests);
            history.setText(VERDICT, commit, verdict);
            if (verdict.equals("skip")) {
                skipped[commit] = true;
                history.mark(VERDICT, commit, "visited");
            } else if (verdict.equals("pass")) { // everything up to here is good
                for (int c = good + 1; c <= commit; c++) {
                    history.mark(VERDICT, c, "done");
                }
                good = commit;
            } else { // everything from here on is bad
                for (int c = commit; c < bad; c++) {
                    history.mark(VERDICT, c, "path");
                }
                bad = commit;
            }
            t.set("in doubt", bad - good);
        }
        return new Outcome(good, bad, tests);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Good");
        t.legend("path", "Bad");
        t.legend("active", "Being tested");
        t.legend("visited", "Cannot be tested");
        t.legend("target", "First bad commit");
        t.legend("pivot", "The commit that really broke it");
        int commits = input.get("commits").asInt();
        int firstBad = input.get("first_bad").asInt();
        List<String> labels = new ArrayList<>();
        for (int c = 0; c < commits; c++) {
            labels.add("c" + (c + 1));
        }
        TracedGrid history = t.table("history", List.of("verdict", "test number"), labels);
        Outcome found = bisect(history, commits, firstBad, input.get("untestable").asIntArray(),
                input.get("flaky").asIntArray(), t);
        int good = found.good();
        int bad = found.bad();
        for (int c = good + 1; c <= bad; c++) {
            history.mark(VERDICT, c, "target");
        }
        if (bad - good > 1) {
            t.note("The first bad commit is one of c" + (good + 2) + " to c" + (bad + 1)
                    + ". The others in that range cannot be tested, so " + found.tests()
                    + " tests narrow the search to " + (bad - good) + " commits and no further");
        } else if (bad == firstBad) {
            t.note("c" + (bad + 1) + " is the first bad commit, found with " + found.tests()
                    + " tests. Testing the commits one at a time from c2 would have taken " + firstBad);
        } else {
            history.mark(VERDICT, firstBad, "pivot");
            t.note("The search reports c" + (bad + 1) + ", but the change that broke the test is in c"
                    + (firstBad + 1)
                    + ". One wrong verdict threw away the half that held it, and no later test looks there again");
        }
    }
}
