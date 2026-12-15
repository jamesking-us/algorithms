// Myers diff: the shortest edit script that turns sequence a into sequence b. In the edit graph a
// step right deletes a character of a, a step down inserts a character of b, and a diagonal step
// keeps a character the two share and costs nothing. For D = 0, 1, 2, ... the algorithm finds, on
// every diagonal, the furthest point reachable with D edits, until one of them is the far corner;
// then it walks back through the saved rounds to list the edits.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class MyersDiff {
    private MyersDiff() {}

    /** One step of an edit script: "keep", "delete" or "insert", and the character it is about. */
    public record Step(String action, char c) {}

    /** One label per row or column: an empty one for the start, then each character. */
    private static List<String> labels(String s) {
        List<String> labels = new ArrayList<>();
        labels.add("");
        for (int i = 0; i < s.length(); i++) {
            labels.add(String.valueOf(s.charAt(i)));
        }
        return labels;
    }

    /**
     * Explore until the corner is reached. Return, for every D tried, the furthest x on each
     * diagonal after that round: entry k + offset is diagonal k, where k = x - y.
     */
    private static List<int[]> shortestEdit(String a, String b, TracedGrid graph, TracedGrid furthest, Tracer t) {
        int n = a.length();
        int m = b.length();
        int offset = n + m + 1;
        int[] v = new int[2 * offset + 1]; // v[k + offset]: the furthest x reached on diagonal k
        List<int[]> history = new ArrayList<>();
        for (int d = 0; d <= n + m; d++) {
            t.set("edits", d);
            for (int k = -d; k <= d; k += 2) {
                // Reach diagonal k from a neighbour with one edit: down from k + 1 or right from k - 1,
                // whichever gets further.
                int x;
                if (k == -d || (k != d && v[k - 1 + offset] < v[k + 1 + offset])) {
                    x = v[k + 1 + offset]; // down: insert b[y - 1]
                } else {
                    x = v[k - 1 + offset] + 1; // right: delete a[x - 1]
                }
                int y = x - k;
                boolean inside = x <= n && y <= m; // the loop also visits points past the edges, which are not drawn
                if (inside) {
                    graph.set(y, x, d);
                }
                while (x < n && y < m && a.charAt(x) == b.charAt(y)) {
                    x++; // a snake: matching characters cost nothing
                    y++;
                    graph.set(y, x, d);
                    graph.mark(y, x, "visited");
                }
                v[k + offset] = x;
                if (-m <= k && k <= n) {
                    furthest.set(0, k + m, x);
                }
                if (x >= n && y >= m) {
                    history.add(v.clone());
                    return history;
                }
            }
            history.add(v.clone());
        }
        return history;
    }

    /** Follow the saved rounds from the corner back to the start. Return the edit script in order. */
    private static List<Step> walkBack(String a, String b, List<int[]> history, TracedGrid graph) {
        int n = a.length();
        int m = b.length();
        int offset = n + m + 1;
        List<Step> script = new ArrayList<>();
        int x = n;
        int y = m;
        for (int d = history.size() - 1; d > 0; d--) {
            int[] v = history.get(d - 1);
            int k = x - y;
            int previousK;
            if (k == -d || (k != d && v[k - 1 + offset] < v[k + 1 + offset])) {
                previousK = k + 1;
            } else {
                previousK = k - 1;
            }
            int previousX = v[previousK + offset];
            int previousY = previousX - previousK;
            while (x > previousX && y > previousY) {
                graph.mark(y, x, "path");
                x--;
                y--;
                script.add(new Step("keep", a.charAt(x)));
            }
            graph.mark(y, x, "path");
            if (x == previousX) {
                script.add(new Step("insert", b.charAt(previousY)));
            } else {
                script.add(new Step("delete", a.charAt(previousX)));
            }
            x = previousX;
            y = previousY;
        }
        while (x > 0) { // the snake of round 0 runs back to the start
            graph.mark(y, x, "path");
            x--;
            y--;
            script.add(new Step("keep", a.charAt(x)));
        }
        graph.mark(0, 0, "path");
        Collections.reverse(script);
        return script;
    }

    /** The shortest edit script from a to b. */
    public static List<Step> diff(String a, String b, Tracer t) {
        TracedGrid graph = t.table("edit graph", labels(b), labels(a));
        List<String> diagonals = new ArrayList<>();
        for (int k = -b.length(); k <= a.length(); k++) {
            diagonals.add(String.valueOf(k));
        }
        TracedGrid furthest = t.table("furthest x", List.of("x"), diagonals);
        TracedText out = t.text("diff", "");
        List<int[]> history = shortestEdit(a, b, graph, furthest, t);
        List<Step> script = walkBack(a, b, history, graph);
        for (Step step : script) {
            int at = out.size();
            if (step.action().equals("keep")) {
                out.append(" " + step.c());
            } else if (step.action().equals("delete")) {
                out.append("-" + step.c());
                out.mark(at, "rejected");
                out.mark(at + 1, "rejected");
            } else {
                out.append("+" + step.c());
                out.mark(at, "done");
                out.mark(at + 1, "done");
            }
        }
        return script;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Snake");
        t.legend("path", "Shortest edit path");
        t.legend("rejected", "Deleted");
        t.legend("done", "Inserted");
        diff(input.get("a").asString(), input.get("b").asString(), t);
    }
}
