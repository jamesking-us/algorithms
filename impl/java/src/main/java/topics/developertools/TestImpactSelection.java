// Test impact selection: after a change, run only the tests that the change can affect. The build
// knows which file imports which. From the changed file, follow those edges to everything that imports it,
// directly or through other files; the tests reached that way are selected and the rest are skipped. The
// answer is only as good as the graph: an import made while the program runs is on no list, and a test
// that depends on it is skipped although the change can break it.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;

public final class TestImpactSelection {
    private TestImpactSelection() {}

    /** One import: file `user` imports file `used`. */
    public record Import(int used, int user) {}

    /** For each file, the files that import it. */
    public static List<List<Integer>> usersOf(int files, List<Import> edges) {
        List<List<Integer>> users = new ArrayList<>();
        for (int f = 0; f < files; f++) {
            users.add(new ArrayList<>());
        }
        for (Import edge : edges) {
            users.get(edge.used()).add(edge.user());
        }
        return users;
    }

    /**
     * Every file a change to `changed` can affect: the file itself and whatever imports it, through any
     * number of files.
     */
    public static boolean[] reachedFrom(int changed, List<List<Integer>> users) {
        boolean[] reached = new boolean[users.size()];
        reached[changed] = true;
        Deque<Integer> waiting = new ArrayDeque<>();
        waiting.push(changed);
        while (!waiting.isEmpty()) {
            int u = waiting.pop();
            for (int v : users.get(u)) {
                if (!reached[v]) {
                    reached[v] = true;
                    waiting.push(v);
                }
            }
        }
        return reached;
    }

    /**
     * The same walk over the edges the build has recorded, breadth first and shown: return which files the
     * change can affect as far as the build knows.
     */
    public static boolean[] select(TracedGraph g, List<List<Integer>> users, int changed, boolean[] isTest,
            TracedQueue worklist) {
        boolean[] reached = new boolean[g.size()];
        reached[changed] = true;
        g.markNode(changed, "pivot");
        worklist.push(changed);
        while (!worklist.isEmpty()) {
            int u = worklist.pop();
            for (int v : users.get(u)) {
                g.inspect(u, v);
                if (reached[v]) {
                    continue;
                }
                reached[v] = true;
                g.markEdge(u, v, "visited");
                g.markNode(v, isTest[v] ? "path" : "visited");
                worklist.push(v);
            }
        }
        return reached;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Changed");
        t.legend("visited", "Can be affected");
        t.legend("path", "Test selected");
        t.legend("done", "Test skipped");
        t.legend("rejected", "Imported at run time: not in the build's graph");
        t.legend("target", "Skipped, but the change reaches it");
        TracedGraph g = t.graph("files", input.get("graph"));
        int files = g.size();
        int changed = input.get("changed").asInt();
        int[] tests = input.get("tests").asIntArray();
        int[] seconds = input.get("seconds").asIntArray();
        boolean[] isTest = new boolean[files];
        for (int k = 0; k < tests.length; k++) {
            isTest[tests[k]] = true;
            g.setValue(tests[k], seconds[k]);
        }
        List<Import> unrecorded = new ArrayList<>();
        for (Json edge : input.get("unrecorded").asList()) {
            unrecorded.add(new Import(edge.get(0).asInt(), edge.get(1).asInt()));
        }
        for (Import edge : unrecorded) {
            g.markEdge(edge.used(), edge.user(), "rejected");
            g.labelEdge(edge.used(), edge.user(), "at run time");
        }
        List<Import> everyEdge = new ArrayList<>();
        List<Import> recorded = new ArrayList<>();
        for (TracedGraph.Edge edge : g.edges()) {
            Import found = new Import(edge.u(), edge.v());
            everyEdge.add(found);
            if (!unrecorded.contains(found)) {
                recorded.add(found);
            }
        }

        TracedQueue worklist = t.queue("worklist", "files");
        boolean[] reached = select(g, usersOf(files, recorded), changed, isTest, worklist);
        int selected = 0;
        int cost = 0;
        int total = 0;
        for (int k = 0; k < tests.length; k++) {
            total += seconds[k];
            if (reached[tests[k]]) {
                selected++;
                cost += seconds[k];
            } else {
                g.markNode(tests[k], "done");
            }
        }
        t.set("tests selected", selected + " of " + tests.length);
        t.set("seconds to run", cost + " of " + total);

        boolean[] really = reachedFrom(changed, usersOf(files, everyEdge)); // what the change can affect in fact
        List<Integer> missed = new ArrayList<>();
        for (int test : tests) {
            if (really[test] && !reached[test]) {
                missed.add(test);
            }
        }
        String name = g.label(changed);
        if (!missed.isEmpty()) {
            for (Import edge : unrecorded) {
                if (really[edge.used()]) {
                    g.markEdge(edge.used(), edge.user(), "target");
                }
            }
            List<String> names = new ArrayList<>();
            for (int test : missed) {
                g.markNode(test, "target");
                names.add(g.label(test));
            }
            t.note("The graph selects " + selected + " of " + tests.length + " tests, " + cost + " of " + total
                    + " seconds. But " + name + " also reaches " + String.join(", ", names)
                    + ", through an import made at run time that the graph does not have. That was skipped, and if"
                    + " the change breaks it nobody is told");
        } else if (selected == 0) {
            t.note("No test reaches " + name + ", so nothing is selected. That is a hole in the tests, not a sign"
                    + " that the change is safe");
        } else if (selected == tests.length) {
            t.note("Every test imports " + name + ", directly or through other files: all " + tests.length
                    + " are selected and nothing is saved");
        } else {
            t.note(selected + " of " + tests.length + " tests can be affected by the change to " + name
                    + ". Running only those takes " + cost + " of " + total + " seconds");
        }
    }
}
