// Subset construction: turn an NFA into a DFA whose states are the sets of states the NFA can be in.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.TreeSet;

/**
 * The NFA is a graph whose edges carry letters, or nothing (ε). The DFA is built as linked nodes.
 *
 * <p>Every DFA state stands for a set of NFA states, closed under ε-transitions. Its transition
 * on a letter leads to the set the NFA can reach by reading that letter from any of them.
 */
public final class SubsetConstruction {
    private static String setName(List<Integer> states) {
        List<String> parts = new ArrayList<>();
        for (int s : states) parts.add(String.valueOf(s));
        return "{" + String.join(",", parts) + "}";
    }

    /** A, B, C, ... for the DFA's states, in the order they are found. */
    private static String stateName(int k) {
        return k < 26 ? String.valueOf((char) ('A' + k)) : "S" + k;
    }

    /** An arrow of the NFA: where it leads, and its letters; no letters means ε. */
    private record Arrow(int to, String letters) {}

    private final Tracer t;
    private final int start;
    private final boolean[] accepting;
    private final List<List<Arrow>> arrows = new ArrayList<>();
    private final List<Character> alphabet = new ArrayList<>();
    private final TracedGraph nfa;
    private final TracedNodes dfa;
    private final List<List<Integer>> sets = new ArrayList<>(); // the NFA states of each DFA state
    private final Map<String, Integer> found = new HashMap<>(); // a set's name to its DFA state
    private final List<TracedNode> states = new ArrayList<>();
    private final List<String> loops = new ArrayList<>(); // the letters on which each DFA state stays where it is

    public SubsetConstruction(Json input, Tracer t) {
        this.t = t;
        List<Json> positions = input.get("nodes").asList();
        int n = positions.size();
        start = input.get("start").asInt();
        accepting = new boolean[n];
        for (Json s : input.get("accept").asList()) accepting[s.asInt()] = true;
        // The arrows out of each state, in input order.
        String[] loopLetters = new String[n];
        for (int s = 0; s < n; s++) {
            arrows.add(new ArrayList<>());
            loopLetters[s] = "";
        }
        TreeSet<Character> seen = new TreeSet<>();
        List<Json> edges = input.get("edges").asList();
        for (Json edge : edges) {
            int u = edge.get(0).asInt();
            int v = edge.get(1).asInt();
            String letters = edge.get(2).asString();
            arrows.get(u).add(new Arrow(v, letters));
            if (u == v) loopLetters[u] += letters.isEmpty() ? "ε" : letters;
            for (char c : letters.toCharArray()) seen.add(c);
        }
        alphabet.addAll(seen);

        // The drawing cannot show an arrow from a state to itself, so a loop's letters go in the label.
        List<String> nodes = new ArrayList<>();
        for (int s = 0; s < n; s++) {
            String label = s + (loopLetters[s].isEmpty() ? "" : " ↺" + loopLetters[s]);
            nodes.add("{\"label\": \"" + label + "\", \"x\": " + positions.get(s).get(0).asDouble()
                    + ", \"y\": " + positions.get(s).get(1).asDouble() + "}");
        }
        List<String> drawn = new ArrayList<>();
        for (Json edge : edges) {
            if (edge.get(0).asInt() != edge.get(1).asInt()) {
                drawn.add("[" + edge.get(0).asInt() + ", " + edge.get(1).asInt() + "]");
            }
        }
        nfa = t.graph("nfa", Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes)
                + "], \"edges\": [" + String.join(", ", drawn) + "]}"));
        for (Json edge : edges) {
            int u = edge.get(0).asInt();
            int v = edge.get(1).asInt();
            if (u != v) {
                String letters = edge.get(2).asString();
                List<String> shown = new ArrayList<>();
                for (char c : letters.toCharArray()) shown.add(String.valueOf(c));
                nfa.labelEdge(u, v, letters.isEmpty() ? "ε" : String.join(",", shown));
            }
        }
        for (int s = 0; s < n; s++) {
            if (accepting[s]) nfa.markNode(s, "target");
        }
        dfa = t.nodes("dfa", "tree");
    }

    /** How an NFA state is drawn when it is not in play: accepting states stay marked. */
    private String rest(int s) {
        return accepting[s] ? "target" : "idle";
    }

    /** The NFA states one arrow labelled {@code letter} away from any of {@code from}. */
    private List<Integer> move(List<Integer> from, char letter) {
        List<Integer> reached = new ArrayList<>();
        for (int s : from) {
            for (Arrow arrow : arrows.get(s)) {
                if (arrow.letters().indexOf(letter) >= 0) {
                    nfa.inspect(s, arrow.to());
                    if (!reached.contains(arrow.to())) {
                        reached.add(arrow.to());
                        nfa.markNode(arrow.to(), "frontier");
                    }
                }
            }
        }
        return reached;
    }

    /** {@code from} and every NFA state reachable from them along ε-arrows alone, in increasing order. */
    private List<Integer> closure(List<Integer> from) {
        boolean[] inside = new boolean[arrows.size()];
        for (int s : from) inside[s] = true;
        List<Integer> stack = new ArrayList<>(from);
        while (!stack.isEmpty()) {
            int s = stack.remove(stack.size() - 1);
            for (Arrow arrow : arrows.get(s)) {
                if (arrow.letters().isEmpty()) {
                    nfa.inspect(s, arrow.to());
                    if (!inside[arrow.to()]) {
                        inside[arrow.to()] = true;
                        nfa.markNode(arrow.to(), "frontier");
                        stack.add(arrow.to());
                    }
                }
            }
        }
        List<Integer> result = new ArrayList<>();
        for (int s = 0; s < inside.length; s++) {
            if (inside[s]) result.add(s);
        }
        return result;
    }

    /** The DFA state for a set of NFA states, made if the set has not been seen before. */
    private int stateFor(List<Integer> members) {
        String name = setName(members);
        Integer known = found.get(name);
        if (known != null) return known;
        int k = sets.size();
        sets.add(members);
        found.put(name, k);
        states.add(dfa.create(k, stateName(k)));
        loops.add("");
        t.set(stateName(k), name);
        states.get(k).mark("frontier");
        return k;
    }

    public void build() {
        nfa.markNode(start, "frontier");
        stateFor(closure(List.of(start)));
        for (int s : sets.get(0)) nfa.markNode(s, rest(s));
        // The states not yet processed are those from k on, in the order found.
        for (int k = 0; k < sets.size(); k++) {
            List<Integer> current = sets.get(k);
            states.get(k).mark("active");
            for (int s : current) nfa.markNode(s, "active");
            for (char letter : alphabet) {
                t.set("letter", String.valueOf(letter));
                List<Integer> reached = closure(move(current, letter));
                if (!reached.isEmpty()) { // no arrow at all is left out, rather than leading to an empty set
                    int target = stateFor(reached);
                    if (target == k) {
                        loops.set(k, loops.get(k) + letter);
                        states.get(k).note("↺" + loops.get(k));
                    } else {
                        states.get(k).setChild(String.valueOf(letter), states.get(target));
                    }
                }
                for (int s : reached) {
                    nfa.markNode(s, current.contains(s) ? "active" : rest(s));
                }
            }
            for (int s : current) nfa.markNode(s, rest(s));
            states.get(k).mark("done");
        }
        t.set("letter", null);
        for (int k = 0; k < sets.size(); k++) {
            boolean accepts = false;
            for (int s : sets.get(k)) accepts |= accepting[s];
            if (accepts) {
                states.get(k).mark("target");
            }
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("target", "Accepting");
        t.legend("done", "Processed");
        new SubsetConstruction(input, t).build();
    }
}
