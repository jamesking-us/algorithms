// Incremental build: after an edit, rebuild only what the edit can have changed. Each target's inputs
// are its own source and the outputs of the targets it depends on. Walk the targets in dependency order;
// if the hash of a target's inputs is the one recorded at the last build, its old output is still right (a
// cache hit), otherwise it is rebuilt. A rebuilt target whose output comes out the same as before changes
// nothing for the targets after it: the early cut-off. The compiler is a stand-in that hashes the source
// without its comments.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class IncrementalBuild {
    private IncrementalBuild() {}

    private static final int KEY_WAS = 0; // the columns of the table of hashes
    private static final int KEY_IS = 1;
    private static final int OUTPUT_WAS = 2;
    private static final int OUTPUT_IS = 3;

    /** The input hash and the output hash recorded for each target. */
    public record Hashes(int[] keys, int[] outputs) {}

    /** Which targets were rebuilt, and the output hash of each target. */
    public record Result(boolean[] rebuilt, int[] outputs) {}

    /**
     * 32-bit FNV-1a: for each byte, xor it in, then multiply by the FNV prime, keeping 32 bits. Java has no
     * unsigned 32-bit type, so the hash is held in a long.
     */
    public static long fnv1a(String text) {
        long h = 2166136261L;
        for (int i = 0; i < text.length(); i++) {
            h ^= text.charAt(i);
            h = (h * 16777619L) % 4294967296L;
        }
        return h;
    }

    /** Fold a 32-bit hash to 16 bits by xoring its two halves, so that four hex digits show it. */
    public static int fold16(long h) {
        return (int) ((h >> 16) ^ (h % 65536));
    }

    /** A 16-bit hash as four hexadecimal digits. */
    public static String hex4(int h) {
        String digits = "0123456789abcdef";
        StringBuilder out = new StringBuilder();
        for (int shift = 12; shift >= 0; shift -= 4) {
            out.append(digits.charAt((h >> shift) % 16));
        }
        return out.toString();
    }

    /** The source as the compiler sees it: without a comment that starts at "#" or the spaces before it. */
    public static String withoutComment(String source) {
        int end = source.indexOf('#');
        if (end < 0) {
            end = source.length();
        }
        while (end > 0 && source.charAt(end - 1) == ' ') {
            end--;
        }
        return source.substring(0, end);
    }

    /** The hash of everything a target is built from: its source, byte for byte, and its inputs' outputs. */
    public static int inputHash(String source, List<Integer> inputs) {
        StringBuilder text = new StringBuilder(source);
        for (int output : inputs) {
            text.append("|").append(hex4(output));
        }
        return fold16(fnv1a(text.toString()));
    }

    /**
     * Stand-in for the compiler. The output, here just its hash, depends on the source without its comments
     * and on the outputs of the inputs.
     */
    public static int compileTarget(String source, List<Integer> inputs) {
        StringBuilder text = new StringBuilder("out:" + withoutComment(source));
        for (int output : inputs) {
            text.append("|").append(hex4(output));
        }
        return fold16(fnv1a(text.toString()));
    }

    /** A topological order of the targets: every target comes after the targets it depends on. */
    public static List<Integer> buildOrder(int targets, List<List<Integer>> needs) {
        int[] waiting = new int[targets]; // how many of its inputs are not yet in the order
        List<Integer> order = new ArrayList<>();
        for (int v = 0; v < targets; v++) {
            waiting[v] = needs.get(v).size();
            if (waiting[v] == 0) {
                order.add(v);
            }
        }
        int done = 0;
        while (done < order.size()) {
            int u = order.get(done);
            done++;
            for (int v = 0; v < targets; v++) {
                if (needs.get(v).contains(u)) {
                    waiting[v]--;
                    if (waiting[v] == 0) {
                        order.add(v);
                    }
                }
            }
        }
        return order;
    }

    /** Build every target. */
    public static Hashes fullBuild(List<Integer> order, List<List<Integer>> needs, List<String> sources) {
        int[] keys = new int[sources.size()];
        int[] outputs = new int[sources.size()];
        for (int v : order) {
            List<Integer> inputs = new ArrayList<>();
            for (int u : needs.get(v)) {
                inputs.add(outputs[u]);
            }
            keys[v] = inputHash(sources.get(v), inputs);
            outputs[v] = compileTarget(sources.get(v), inputs);
        }
        return new Hashes(keys, outputs);
    }

    /**
     * Bring every target up to date after an edit to the source of target `edited`. With `byTimestamp` the
     * rule is the older one: rebuild a target if its source or any of its inputs is newer than its output.
     */
    public static Result incrementalBuild(TracedGraph g, TracedGrid table, List<Integer> order,
            List<List<Integer>> needs, List<String> sources, Hashes old, int edited, boolean byTimestamp) {
        boolean[] rebuilt = new boolean[sources.size()];
        int[] outputs = old.outputs().clone();
        for (int v : order) {
            g.markNode(v, "active");
            List<Integer> inputs = new ArrayList<>();
            boolean newer = v == edited; // is something this target is built from newer than its output?
            for (int u : needs.get(v)) {
                g.inspect(u, v);
                inputs.add(outputs[u]);
                if (rebuilt[u]) {
                    newer = true;
                }
            }
            int key = inputHash(sources.get(v), inputs);
            table.setText(v, KEY_IS, hex4(key));
            boolean stale = byTimestamp ? newer : key != old.keys()[v];
            if (!stale) {
                table.setText(v, OUTPUT_IS, hex4(outputs[v]));
                g.markNode(v, "done"); // a cache hit: the output of the last build is reused
                continue;
            }
            rebuilt[v] = true;
            outputs[v] = compileTarget(sources.get(v), inputs);
            table.setText(v, OUTPUT_IS, hex4(outputs[v]));
            if (outputs[v] == old.outputs()[v]) {
                table.mark(v, OUTPUT_IS, "pivot");
                g.markNode(v, "pivot"); // rebuilt, but nothing after it can tell
            } else {
                table.mark(v, OUTPUT_IS, "frontier");
                g.markNode(v, "frontier");
            }
        }
        return new Result(rebuilt, outputs);
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Being checked");
        t.legend("done", "Cache hit: not rebuilt");
        t.legend("frontier", "Rebuilt");
        t.legend("pivot", "Rebuilt, output unchanged");
        t.legend("target", "Edited");
        TracedGraph g = t.graph("targets", input.get("graph"));
        int n = g.size();
        List<String> names = new ArrayList<>();
        List<List<Integer>> needs = new ArrayList<>(); // the targets each target depends on
        for (int v = 0; v < n; v++) {
            names.add(g.label(v));
            needs.add(new ArrayList<>());
        }
        for (TracedGraph.Edge edge : g.edges()) {
            needs.get(edge.v()).add(edge.u());
        }
        List<String> sources = new ArrayList<>();
        for (Json source : input.get("sources").asList()) {
            sources.add(source.asString());
        }
        int[] costs = input.get("costs").asIntArray();
        List<Integer> order = buildOrder(n, needs);
        Hashes old = fullBuild(order, needs, sources);
        TracedGrid table = t.table("hashes", names, List.of("inputs were", "inputs are", "output was", "output is"));
        for (int v = 0; v < n; v++) {
            table.setText(v, KEY_WAS, hex4(old.keys()[v]));
            table.setText(v, OUTPUT_WAS, hex4(old.outputs()[v]));
        }
        Json edit = input.get("edit");
        int edited = edit.get("target").asInt();
        sources.set(edited, edit.get("source").asString());
        table.mark(edited, KEY_WAS, "target");
        t.note("The source of " + names.get(edited) + " is edited to: " + sources.get(edited));
        boolean byTimestamp = input.get("rule").asString().equals("timestamp");
        Result result = incrementalBuild(g, table, order, needs, sources, old, edited, byTimestamp);
        int work = 0;
        int count = 0;
        int total = 0;
        for (int v = 0; v < n; v++) {
            total += costs[v];
            if (result.rebuilt()[v]) {
                work += costs[v];
                count++;
            }
        }
        boolean unchanged = Arrays.equals(result.outputs(), old.outputs());
        t.set("targets rebuilt", count + " of " + n);
        t.set("seconds of work", work + " of " + total);
        if (byTimestamp && unchanged) {
            t.note("By timestamps " + count + " of " + n + " targets were rebuilt, and every output came out as it was");
        } else if (count == n) {
            t.note("Every target is built from " + names.get(edited) + ", directly or through others, so all " + n
                    + " are rebuilt: nothing is saved");
        } else if (count == 1 && unchanged) {
            t.note(names.get(edited) + " was rebuilt and its output did not change, so the build stops there: 1 of "
                    + n + " targets, " + work + " of " + total + " seconds");
        } else {
            t.note(count + " of " + n + " targets were rebuilt, " + work + " of " + total
                    + " seconds; the rest were cache hits");
        }
    }
}
