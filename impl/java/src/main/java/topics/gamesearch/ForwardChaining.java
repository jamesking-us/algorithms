// Forward and backward chaining: derive a goal from facts and if-then rules, from the facts up or from the goal down.
package topics.gamesearch;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedQueue;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class ForwardChaining {
    private ForwardChaining() {}

    /**
     * Horn rules "if all of these, then that" over named symbols, drawn as an AND-OR graph.
     *
     * <p>Symbols are the first nodes, then one node per rule. Every premise has an arrow into its
     * rule, and every rule an arrow to its conclusion.
     */
    static final class Rules {
        final List<String> names = new ArrayList<>();
        final List<int[]> premises = new ArrayList<>();
        final List<Integer> conclusion = new ArrayList<>();
        final List<Integer> facts = new ArrayList<>();
        final boolean[] isFact;
        final int goal;

        Rules(Json input) {
            for (Json symbol : input.get("symbols").asList()) {
                names.add(symbol.get("label").asString());
            }
            for (Json rule : input.get("rules").asList()) {
                List<Json> premise = rule.get("if").asList();
                int[] indices = new int[premise.size()];
                for (int i = 0; i < indices.length; i++) {
                    indices[i] = names.indexOf(premise.get(i).asString());
                }
                premises.add(indices);
                conclusion.add(names.indexOf(rule.get("then").asString()));
            }
            isFact = new boolean[names.size()];
            for (Json name : input.get("facts").asList()) {
                int fact = names.indexOf(name.asString());
                facts.add(fact);
                isFact[fact] = true;
            }
            goal = names.indexOf(input.get("goal").asString());
        }

        /** The graph node of a rule. */
        int node(int rule) {
            return names.size() + rule;
        }

        Json drawing(Json input) {
            List<String> nodes = new ArrayList<>();
            List<String> edges = new ArrayList<>();
            for (Json s : input.get("symbols").asList()) {
                nodes.add("{\"label\": \"" + s.get("label").asString() + "\", \"x\": " + s.get("x").asDouble()
                        + ", \"y\": " + s.get("y").asDouble() + "}");
            }
            List<Json> rules = input.get("rules").asList();
            for (int r = 0; r < rules.size(); r++) {
                Json rule = rules.get(r);
                nodes.add("{\"label\": \"r" + (r + 1) + "\", \"x\": " + rule.get("x").asDouble() + ", \"y\": "
                        + rule.get("y").asDouble() + "}");
                for (int p : premises.get(r)) {
                    edges.add("[" + p + ", " + node(r) + "]");
                }
                edges.add("[" + node(r) + ", " + conclusion.get(r) + "]");
            }
            return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes)
                    + "], \"edges\": [" + String.join(", ", edges) + "]}");
        }

        /** Mark the rules that derived a symbol, all the way down to the facts. */
        void showProof(TracedGraph graph, int symbol, int[] used) {
            graph.markNode(symbol, "path");
            int r = used[symbol];
            if (r == -1) {
                return; // a fact
            }
            graph.markEdge(node(r), symbol, "path");
            graph.markNode(node(r), "path");
            for (int p : premises.get(r)) {
                graph.markEdge(p, node(r), "path");
                showProof(graph, p, used);
            }
        }
    }

    /**
     * Fire every rule whose premises are all known, until the goal is derived or nothing new follows.
     *
     * <p>Each rule keeps a count of its premises not yet known; the agenda holds symbols known to be
     * true but not yet used.
     */
    static boolean forward(Rules rules, TracedGraph graph, Tracer t) {
        int[] count = new int[rules.premises.size()];
        for (int r = 0; r < count.length; r++) {
            count[r] = rules.premises.get(r).length;
        }
        for (int r = 0; r < count.length; r++) {
            graph.setValue(rules.node(r), count[r]);
        }
        boolean[] known = new boolean[rules.names.size()];
        int[] used = new int[rules.names.size()]; // the rule that first derived each symbol
        Arrays.fill(used, -1);
        TracedQueue agenda = t.queue("agenda", "rules");
        for (int fact : rules.facts) {
            agenda.push(fact);
            graph.markNode(fact, "frontier");
        }
        while (!agenda.isEmpty()) {
            int p = agenda.pop();
            if (p == rules.goal) {
                known[p] = true;
                t.note(rules.names.get(p) + " is on the agenda: the goal follows from the facts");
                rules.showProof(graph, p, used);
                return true;
            }
            if (known[p]) {
                continue;
            }
            known[p] = true;
            graph.markNode(p, "done");
            for (int ruleNode : graph.neighbors(p)) {
                int r = ruleNode - rules.names.size();
                count[r]--;
                graph.setValue(ruleNode, count[r]);
                if (count[r] == 0) {
                    // Every premise is known: the rule fires and its conclusion joins the agenda.
                    int q = rules.conclusion.get(r);
                    graph.markNode(ruleNode, "done");
                    graph.markEdge(ruleNode, q, "done");
                    if (used[q] == -1 && !rules.isFact[q]) {
                        used[q] = r;
                    }
                    agenda.push(q);
                    graph.markNode(q, "frontier");
                }
            }
        }
        t.note("The agenda is empty and " + rules.names.get(rules.goal) + " was never derived: it does not follow");
        return false;
    }

    /**
     * Work down from the goal: a symbol holds if it is a fact, or if some rule concludes it and
     * every premise of that rule holds. A symbol already being proved further up is not tried again.
     */
    static final class BackwardChaining {
        private final Rules rules;
        private final TracedGraph graph;
        private final Tracer t;
        private final boolean[] known;
        private final boolean[] open; // symbols on the stack of goals
        private final TracedStack goals;
        final int[] used; // the rule that proved each symbol

        BackwardChaining(Rules rules, TracedGraph graph, Tracer t) {
            this.rules = rules;
            this.graph = graph;
            this.t = t;
            known = new boolean[rules.names.size()];
            used = new int[rules.names.size()];
            Arrays.fill(used, -1);
            open = new boolean[rules.names.size()];
            goals = t.stack("goals", "rules");
            for (int fact : rules.facts) {
                known[fact] = true;
                graph.markNode(fact, "done");
            }
        }

        boolean prove(int q) {
            if (known[q]) {
                return true;
            }
            if (open[q]) {
                t.note(rules.names.get(q) + " is already being proved further up: going round a loop proves nothing");
                return false;
            }
            t.enter("prove", "goal", rules.names.get(q));
            open[q] = true;
            goals.push(q);
            graph.markNode(q, "active");
            for (int r = 0; r < rules.premises.size(); r++) {
                if (rules.conclusion.get(r) != q) {
                    continue;
                }
                graph.inspect(rules.node(r), q);
                graph.markNode(rules.node(r), "frontier");
                boolean holds = true;
                for (int p : rules.premises.get(r)) {
                    if (!prove(p)) {
                        holds = false;
                        break;
                    }
                }
                if (holds) {
                    known[q] = true;
                    used[q] = r;
                    graph.markNode(rules.node(r), "done");
                    graph.markEdge(rules.node(r), q, "done");
                    graph.markNode(q, "done");
                    break;
                }
                graph.markNode(rules.node(r), "rejected");
            }
            if (!known[q]) {
                graph.markNode(q, "rejected");
            }
            goals.pop();
            open[q] = false;
            t.exit();
            return known[q];
        }
    }

    /** Whether the goal follows from the facts and rules, by the method the input names. */
    public static boolean solve(Json input, Tracer t) {
        Rules rules = new Rules(input);
        TracedGraph graph = t.graph("rules", rules.drawing(input));
        graph.markNode(rules.goal, "target");
        if (input.get("method").asString().equals("forward")) {
            return forward(rules, graph, t);
        }
        BackwardChaining backward = new BackwardChaining(rules, graph, t);
        if (backward.prove(rules.goal)) {
            t.note(rules.names.get(rules.goal) + " is proved: the goal follows from the facts");
            rules.showProof(graph, rules.goal, backward.used);
            return true;
        }
        t.note("Every rule for " + rules.names.get(rules.goal) + " failed: it does not follow");
        return false;
    }

    public static void run(Json input, Tracer t) {
        solve(input, t);
    }
}
