// Fractional cascading: search several sorted lists for the same value with one binary search, then a
// constant amount of work per list, by copying every second value of each list into the list above.
package topics.searching;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

public final class FractionalCascading {
    private FractionalCascading() {}

    /**
     * One augmented list: the native values of its own list merged with every second value of the level below.
     *
     * <p>values[p] is the value at position p; native[p] says whether it came from this level's own list.
     * firstNative[p] is the index, in the level's own list, of the first native value at or after position p.
     * bridge[p] is the position in the level below of the first promoted copy at or after p (or the end).
     * Both have one more entry than values, for a search that runs off the end.
     */
    static final class Level {
        final List<Integer> values = new ArrayList<>();
        final List<Boolean> nativeValue = new ArrayList<>();
        final List<Integer> source = new ArrayList<>(); // where a promoted copy came from in the level below; -1 for natives
        final List<Integer> firstNative = new ArrayList<>();
        final List<Integer> bridge = new ArrayList<>();
        final int natives;

        Level(int[] own, Level below) {
            List<Integer> promoted = new ArrayList<>();
            if (below != null) {
                for (int s = 1; s < below.size(); s += 2) {
                    promoted.add(s);
                }
            }
            int i = 0;
            int j = 0;
            while (i < own.length || j < promoted.size()) {
                if (j == promoted.size() || (i < own.length && own[i] <= below.values.get(promoted.get(j)))) {
                    values.add(own[i]);
                    nativeValue.add(true);
                    source.add(-1);
                    i++;
                } else {
                    values.add(below.values.get(promoted.get(j)));
                    nativeValue.add(false);
                    source.add(promoted.get(j));
                    j++;
                }
            }
            int belowSize = below == null ? 0 : below.size();
            int count = 0;
            int copies = 0;
            for (int p = 0; p <= values.size(); p++) {
                firstNative.add(count);
                bridge.add(Math.min(2 * copies + 1, belowSize));
                if (p < values.size()) {
                    if (nativeValue.get(p)) {
                        count++;
                    } else {
                        copies++;
                    }
                }
            }
            natives = count;
        }

        int size() {
            return values.size();
        }

        boolean isNative(int p) {
            return nativeValue.get(p);
        }
    }

    /**
     * The augmented lists, from the bottom up: the last list as it is, each one above merged with every
     * second value of the one below.
     */
    static List<Level> build(int[][] lists) {
        List<Level> levels = new ArrayList<>();
        Level below = null;
        for (int k = lists.length - 1; k >= 0; k--) {
            below = new Level(lists[k], below);
            levels.add(below);
        }
        Collections.reverse(levels);
        return levels;
    }

    /** For each list, the index of its first value &gt;= x (its length if there is none). */
    private static int[] searchAll(List<Level> levels, TracedGraph g, int[] first, TracedGrid answers, Tracer t,
            int query, int x) {
        t.set("x", x);
        int[] found = new int[levels.size()];
        List<int[]> nodes = new ArrayList<>(); // {level, position} of every node whose mark changed, to put back
        List<int[]> bridges = new ArrayList<>(); // {level, position} of every bridge followed
        // One binary search, in the top augmented list only.
        Level top = levels.get(0);
        int lo = 0;
        int hi = top.size();
        while (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            g.markNode(first[0] + mid, "active");
            if (top.values.get(mid) < x) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
            g.markNode(first[0] + mid, base(top, mid));
        }
        int p = lo;
        for (int k = 0; k < levels.size(); k++) {
            Level level = levels.get(k);
            if (k > 0) {
                // Follow the bridge down: the first value >= x in this level is at d or just before it.
                Level above = levels.get(k - 1);
                int d = above.bridge.get(p);
                if (d < level.size()) {
                    int copy = bridgeFrom(above, p);
                    g.markEdge(first[k - 1] + copy, first[k] + d, "path");
                    bridges.add(new int[] {k - 1, copy});
                }
                p = d;
                if (d > 0) {
                    g.markNode(first[k] + d - 1, "active");
                    if (level.values.get(d - 1) >= x) {
                        p = d - 1; // its mark changes again just below
                    } else {
                        g.markNode(first[k] + d - 1, base(level, d - 1));
                    }
                }
            }
            int answer = level.firstNative.get(p);
            found[k] = answer;
            int at = nativePosition(level, answer);
            if (p < level.size() && p != at) {
                g.markNode(first[k] + p, "pivot");
                nodes.add(new int[] {k, p});
            }
            if (answer < level.natives) {
                g.markNode(first[k] + at, "path");
                nodes.add(new int[] {k, at});
                answers.set(k, query, level.values.get(at));
            } else {
                answers.setText(k, query, "none");
            }
        }
        // Put the picture back for the next query.
        for (int[] bridge : bridges) {
            int k = bridge[0];
            int q = bridge[1];
            g.markEdge(first[k] + q, first[k + 1] + levels.get(k).source.get(q), "tree");
        }
        for (int[] node : nodes) {
            g.markNode(first[node[0]] + node[1], base(levels.get(node[0]), node[1]));
        }
        return found;
    }

    /** The mark a node has between queries: promoted copies stand out, native values do not. */
    private static String base(Level level, int p) {
        return level.isNative(p) ? "idle" : "frontier";
    }

    /** The position of the first promoted copy at or after p. */
    private static int bridgeFrom(Level level, int p) {
        while (level.isNative(p)) {
            p++;
        }
        return p;
    }

    /** The position in the augmented list of the native value with this index in the level's own list. */
    private static int nativePosition(Level level, int index) {
        for (int p = 0; p < level.size(); p++) {
            if (level.isNative(p)) {
                if (index == 0) {
                    return p;
                }
                index--;
            }
        }
        return level.size();
    }

    /**
     * Each augmented list as a row of nodes, top to bottom, joined left to right; each promoted copy joined
     * by a bridge to the value it copies in the row below.
     */
    private static Json graphSpec(List<Level> levels) {
        int widest = 0;
        for (Level level : levels) {
            widest = Math.max(widest, level.size());
        }
        List<String> nodes = new ArrayList<>();
        List<String> edges = new ArrayList<>();
        int first = 0;
        for (int k = 0; k < levels.size(); k++) {
            int size = levels.get(k).size();
            for (int p = 0; p < size; p++) {
                double x = (p + 0.5 + (widest - size) / 2.0) / widest;
                double y = 0.1 + 0.8 * k / Math.max(1, levels.size() - 1);
                nodes.add("{\"label\": \"" + levels.get(k).values.get(p) + "\", \"x\": " + x + ", \"y\": " + y + "}");
                if (p > 0) {
                    edges.add("[" + (first + p - 1) + ", " + (first + p) + ", 1]");
                }
            }
            if (k > 0) {
                Level above = levels.get(k - 1);
                int aboveFirst = first - above.size();
                for (int q = 0; q < above.size(); q++) {
                    int source = above.source.get(q);
                    if (source >= 0) {
                        edges.add("[" + (aboveFirst + q) + ", " + (first + source) + ", 1]");
                    }
                }
            }
            first += size;
        }
        return Json.parse("{\"directed\": false, \"nodes\": [" + String.join(", ", nodes) + "], \"edges\": ["
                + String.join(", ", edges) + "]}");
    }

    /** For each query x, the index in each list of its first value &gt;= x. */
    public static int[][] search(int[][] lists, int[] queries, Tracer t) {
        List<Level> levels = build(lists);
        t.legend("frontier", "Promoted copy");
        t.legend("tree", "Bridge");
        t.legend("pivot", "First value >= x");
        t.legend("path", "Answer");
        TracedGraph g = t.graph("lists", graphSpec(levels));
        int[] first = new int[levels.size()];
        int total = 0;
        for (int k = 0; k < levels.size(); k++) {
            first[k] = total;
            total += levels.get(k).size();
        }
        List<String> rows = new ArrayList<>();
        for (int k = 0; k < lists.length; k++) {
            rows.add("list " + (k + 1));
        }
        List<String> cols = new ArrayList<>();
        for (int x : queries) {
            cols.add("x = " + x);
        }
        TracedGrid answers = t.table("answers", rows, cols);
        // Show how the structure was built, bottom up.
        int count = levels.size();
        t.note("Row " + count + " is list " + count + " as it is; each row above adds copies of every second value below it");
        for (int k = count - 2; k >= 0; k--) {
            t.note("Row " + (k + 1) + ": list " + (k + 1) + " merged with every second value of row " + (k + 2));
            Level level = levels.get(k);
            for (int q = 0; q < level.size(); q++) {
                int source = level.source.get(q);
                if (source >= 0) {
                    g.markNode(first[k] + q, "frontier");
                    g.markEdge(first[k] + q, first[k + 1] + source, "tree");
                }
            }
        }
        int[][] results = new int[queries.length][];
        for (int query = 0; query < queries.length; query++) {
            int x = queries[query];
            t.note("Find the first value >= " + x + " in every list: binary search the top row, then follow bridges down");
            results[query] = searchAll(levels, g, first, answers, t, query, x);
        }
        return results;
    }

    public static void run(Json input, Tracer t) {
        List<Json> items = input.get("lists").asList();
        int[][] lists = new int[items.size()][];
        for (int k = 0; k < items.size(); k++) {
            lists[k] = items.get(k).asIntArray();
        }
        search(lists, input.get("queries").asIntArray(), t);
    }
}
