// DFA minimisation by Moore's partition refinement: split the states into blocks until no letter can tell two states of a block apart.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.TreeSet;

/** A complete DFA: from every state, one transition on every letter. State 0 is the start. */
public final class DfaMinimisation {
    /** An arrow and its letters. */
    private static final class Arrow {
        final int u;
        final int v;
        String letters;

        Arrow(int u, int v, String letters) {
            this.u = u;
            this.v = v;
            this.letters = letters;
        }
    }

    /** Add a letter to the arrow u → v, or a new arrow; arrows keep the order in which they first appear. */
    private static void addLetter(List<Arrow> arrows, int u, int v, char letter) {
        for (Arrow arrow : arrows) {
            if (arrow.u == u && arrow.v == v) {
                arrow.letters += letter;
                return;
            }
        }
        arrows.add(new Arrow(u, v, String.valueOf(letter)));
    }

    /**
     * A directed graph in the standard shape. Arrows from a state to itself go in its label instead,
     * since the drawing cannot show them.
     */
    private static Json drawing(List<String> labels, List<double[]> places, List<Arrow> arrows) {
        List<String> nodes = new ArrayList<>();
        for (int s = 0; s < labels.size(); s++) {
            String loop = "";
            for (Arrow arrow : arrows) {
                if (arrow.u == s && arrow.v == s) loop = arrow.letters;
            }
            String label = labels.get(s) + (loop.isEmpty() ? "" : " ↺" + loop);
            nodes.add("{\"label\": \"" + label + "\", \"x\": " + places.get(s)[0] + ", \"y\": " + places.get(s)[1] + "}");
        }
        List<String> edges = new ArrayList<>();
        for (Arrow arrow : arrows) {
            if (arrow.u != arrow.v) edges.add("[" + arrow.u + ", " + arrow.v + "]");
        }
        return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes)
                + "], \"edges\": [" + String.join(", ", edges) + "]}");
    }

    private static void labelArrows(TracedGraph graph, List<Arrow> arrows) {
        for (Arrow arrow : arrows) {
            if (arrow.u != arrow.v) {
                List<String> shown = new ArrayList<>();
                for (char c : arrow.letters.toCharArray()) shown.add(String.valueOf(c));
                graph.labelEdge(arrow.u, arrow.v, String.join(",", shown));
            }
        }
    }

    private final Tracer t;
    private final List<double[]> places = new ArrayList<>();
    private final boolean[] accepting;
    private final List<Character> alphabet = new ArrayList<>();
    private final int[][] delta; // delta[s][c]: where letter c leads from s
    private final TracedGraph graph;
    private final TracedGrid table;
    private final List<Integer> reachable = new ArrayList<>();

    public DfaMinimisation(Json input, Tracer t) {
        this.t = t;
        for (Json place : input.get("nodes").asList()) {
            places.add(new double[] {place.get(0).asDouble(), place.get(1).asDouble()});
        }
        int n = places.size();
        accepting = new boolean[n];
        for (Json s : input.get("accept").asList()) accepting[s.asInt()] = true;
        List<Json> edges = input.get("edges").asList();
        TreeSet<Character> seen = new TreeSet<>();
        for (Json edge : edges) {
            for (char c : edge.get(2).asString().toCharArray()) seen.add(c);
        }
        alphabet.addAll(seen);
        delta = new int[n][alphabet.size()];
        List<Arrow> arrows = new ArrayList<>();
        for (Json edge : edges) {
            int u = edge.get(0).asInt();
            int v = edge.get(1).asInt();
            for (char letter : edge.get(2).asString().toCharArray()) {
                addLetter(arrows, u, v, letter);
                delta[u][alphabet.indexOf(letter)] = v;
            }
        }
        List<String> labels = new ArrayList<>();
        for (int s = 0; s < n; s++) labels.add(String.valueOf(s));
        graph = t.graph("dfa", drawing(labels, places, arrows));
        labelArrows(graph, arrows);
        for (int s = 0; s < n; s++) {
            if (accepting[s]) graph.markNode(s, "target");
        }
        List<String> columns = new ArrayList<>();
        columns.add("block");
        for (char c : alphabet) columns.add(String.valueOf(c));
        table = t.table("blocks", labels, columns);
    }

    /** Only states that some input can reach matter: walk the transitions from the start. */
    public void findReachable() {
        int n = delta.length;
        boolean[] seen = new boolean[n];
        seen[0] = true;
        reachable.add(0);
        for (int head = 0; head < reachable.size(); head++) {
            int s = reachable.get(head);
            for (int c = 0; c < alphabet.size(); c++) {
                int v = delta[s][c];
                graph.inspect(s, v);
                if (!seen[v]) {
                    seen[v] = true;
                    reachable.add(v);
                }
            }
        }
        Collections.sort(reachable);
        for (int s = 0; s < n; s++) {
            if (!seen[s]) graph.markNode(s, "rejected");
        }
    }

    /** Moore's algorithm. Returns the number of blocks in the final partition. */
    public int refine() {
        // Round 0: accepting states and the rest. Blocks are numbered in order of their first state.
        Map<List<Integer>, Integer> number = new HashMap<>();
        for (int s : reachable) {
            int block = number.computeIfAbsent(List.of(accepting[s] ? 1 : 0), key -> number.size());
            table.set(s, 0, block);
            graph.setValue(s, block);
        }
        int count = number.size();
        t.set("blocks", count);
        int rounds = 0;
        while (true) {
            rounds++;
            t.set("round", rounds);
            // Where does each letter lead, block by block?
            for (int s : reachable) {
                for (int c = 0; c < alphabet.size(); c++) {
                    int v = delta[s][c];
                    graph.inspect(s, v);
                    int block = table.get(v, 0);
                    table.set(s, 1 + c, block);
                }
            }
            // States stay together only if they agree on their own block and on every letter's.
            number.clear();
            for (int s : reachable) {
                List<Integer> signature = new ArrayList<>();
                for (int col = 0; col < 1 + alphabet.size(); col++) {
                    signature.add(table.get(s, col));
                }
                int block = number.computeIfAbsent(signature, key -> number.size());
                table.set(s, 0, block);
                graph.setValue(s, block);
            }
            if (number.size() == count) {
                t.note("Round " + rounds + " split no block: the " + count + " blocks are final");
                return count;
            }
            t.note("Round " + rounds + " split " + count + " blocks into " + number.size());
            count = number.size();
            t.set("blocks", count);
        }
    }

    /** One state per block, placed where its first state is, with the transitions of that state. */
    public void buildMinimal(int count) {
        int[] first = new int[count];
        Arrays.fill(first, -1);
        String[] members = new String[count];
        Arrays.fill(members, "");
        for (int s : reachable) {
            int block = table.value(s, 0);
            members[block] += (members[block].isEmpty() ? "" : ",") + s;
            if (first[block] < 0) first[block] = s;
        }
        List<Arrow> arrows = new ArrayList<>();
        for (int block = 0; block < count; block++) {
            for (int c = 0; c < alphabet.size(); c++) {
                int target = table.value(delta[first[block]][c], 0);
                addLetter(arrows, block, target, alphabet.get(c));
            }
        }
        List<double[]> blockPlaces = new ArrayList<>();
        for (int s : first) blockPlaces.add(places.get(s));
        TracedGraph minimal = t.graph("minimal", drawing(List.of(members), blockPlaces, arrows));
        labelArrows(minimal, arrows);
        for (int block = 0; block < count; block++) {
            if (accepting[first[block]]) minimal.markNode(block, "target");
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Accepting");
        t.legend("rejected", "Unreachable");
        DfaMinimisation minimiser = new DfaMinimisation(input, t);
        minimiser.findReachable();
        int count = minimiser.refine();
        minimiser.buildMinimal(count);
    }
}
