// Constrained decoding: before every choice, a state machine for the wanted format masks the tokens that would break it, so the output always parses.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedSymbolStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class ConstrainedDecoding {
    private ConstrainedDecoding() {}

    public static final String END = "<end>"; // the token that stops decoding

    /** Does the token belong to the kind an arrow asks for? A kind is "string", "number" or one exact token. */
    public static boolean fits(String kind, String token) {
        if (kind.equals("string")) {
            return token.charAt(0) == '"';
        }
        if (kind.equals("number")) {
            return token.charAt(0) == '-' || ('0' <= token.charAt(0) && token.charAt(0) <= '9');
        }
        return token.equals(kind);
    }

    /** A finite automaton for one output format. Each arrow accepts one kind of token; state 0 is the start. */
    public static final class Machine {
        private record Arrow(int target, String kind) {}

        final TracedGraph graph;
        final int accept;
        private final List<List<Arrow>> arrows = new ArrayList<>(); // by state

        public Machine(TracedGraph graph, List<String> kinds, int accept) {
            this.graph = graph;
            this.accept = accept;
            for (int state = 0; state < graph.size(); state++) {
                arrows.add(new ArrayList<>());
            }
            List<TracedGraph.Edge> edges = graph.edges();
            for (int e = 0; e < edges.size(); e++) {
                arrows.get(edges.get(e).u()).add(new Arrow(edges.get(e).v(), kinds.get(e)));
                graph.labelEdge(edges.get(e).u(), edges.get(e).v(), kinds.get(e));
            }
        }

        /** The state reached by reading `token` in `state`, or -1 if no arrow accepts it. */
        public int step(int state, String token) {
            for (Arrow arrow : arrows.get(state)) {
                if (fits(arrow.kind(), token)) {
                    return arrow.target();
                }
            }
            return -1;
        }
    }

    /** The allowed token with the highest score in this step's row; the earliest of several equal. -1 if none. */
    public static int highest(TracedGrid scores, int step, boolean[] allowed) {
        int best = -1;
        for (int c = 0; c < scores.cols(); c++) {
            if (allowed[c] && (best < 0 || scores.realValue(step, c) > scores.realValue(step, best))) {
                best = c;
            }
        }
        return best;
    }

    /** Take the top-scoring token at every step, whatever it is, until END or the last step. */
    public static List<String> decodeFreely(TracedGrid scores, List<String> tokens, TracedSymbolStack output) {
        List<String> chosen = new ArrayList<>();
        boolean[] everything = new boolean[tokens.size()];
        Arrays.fill(everything, true);
        for (int step = 0; step < scores.rows(); step++) {
            int best = highest(scores, step, everything);
            scores.mark(step, best, "pivot");
            output.push(tokens.get(best));
            if (tokens.get(best).equals(END)) {
                break;
            }
            chosen.add(tokens.get(best));
        }
        return chosen;
    }

    /** Run the machine over finished text: it parses if every token has an arrow and the walk ends in the accepting state. */
    public static boolean parses(Machine machine, List<String> text, Tracer t) {
        TracedGraph graph = machine.graph;
        int state = 0;
        for (int i = 0; i <= text.size(); i++) {
            String token = i < text.size() ? text.get(i) : END;
            int target = machine.step(state, token);
            if (target < 0) {
                graph.markNode(state, "rejected");
                if (i < text.size()) {
                    t.note("Token " + (i + 1) + " is " + token + ", which no arrow out of state " + graph.label(state)
                            + " accepts: the text does not parse");
                } else {
                    t.note("The text stops in state " + graph.label(state) + ", before the format is complete: it does not parse");
                }
                return false;
            }
            graph.markNode(state, "visited");
            state = target;
        }
        if (state != machine.accept) {
            graph.markNode(state, "rejected");
            t.note("The text stops in state " + graph.label(state) + ", before the format is complete: it does not parse");
            return false;
        }
        graph.markNode(state, "done");
        return true;
    }

    /**
     * At every step mask the tokens the machine has no arrow for, then take the top-scoring token that is left.
     *
     * <p>Returns the text, or null if the steps ran out before the accepting state was reached.
     */
    public static List<String> decodeConstrained(TracedGrid scores, List<String> tokens, Machine machine,
            TracedSymbolStack output, Tracer t) {
        TracedGraph graph = machine.graph;
        List<String> chosen = new ArrayList<>();
        int state = 0;
        graph.markNode(state, "active");
        for (int step = 0; step < scores.rows(); step++) {
            boolean[] allowed = new boolean[tokens.size()];
            for (int c = 0; c < tokens.size(); c++) {
                allowed[c] = machine.step(state, tokens.get(c)) >= 0;
            }
            for (int c = 0; c < tokens.size(); c++) {
                if (!allowed[c]) {
                    scores.mark(step, c, "rejected");
                }
            }
            int best = highest(scores, step, allowed);
            if (best < 0) {
                t.note("No token in the vocabulary fits state " + graph.label(state) + ": decoding is stuck");
                return null;
            }
            scores.mark(step, best, "path");
            output.push(tokens.get(best));
            int target = machine.step(state, tokens.get(best));
            graph.markEdge(state, target, "path");
            if (target != state) {
                graph.markNode(state, "visited");
            }
            if (!tokens.get(best).equals(END)) {
                chosen.add(tokens.get(best));
            }
            state = target;
            if (state == machine.accept) {
                graph.markNode(state, "done");
                return chosen;
            }
            graph.markNode(state, "active");
        }
        t.note("The steps ran out in state " + graph.label(state) + ": a mask cannot finish a text that is cut short");
        return null;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Unconstrained choice");
        t.legend("rejected", "Not allowed here");
        t.legend("path", "Constrained choice");
        t.legend("active", "Current state");
        t.legend("visited", "State passed");
        t.legend("done", "Accepted");
        TracedGrid scores = t.grid("scores", input.get("scores"));
        List<String> tokens = new ArrayList<>();
        for (Json label : input.get("scores").get("col_labels").asList()) {
            tokens.add(label.asString());
        }
        List<String> kinds = new ArrayList<>();
        for (Json kind : input.get("kinds").asList()) {
            kinds.add(kind.asString());
        }
        Machine machine = new Machine(t.graph("machine", input.get("machine")), kinds, input.get("accept").asInt());

        List<String> text = decodeFreely(scores, tokens, t.symbolStack("unconstrained output"));
        if (parses(machine, text, t)) {
            t.note("The unconstrained text " + String.join("", text) + " happens to parse: nothing guaranteed it");
        }

        List<String> masked = decodeConstrained(scores, tokens, machine, t.symbolStack("constrained output"), t);
        if (masked != null) {
            t.note("The constrained text " + String.join("", masked) + " parses: every token followed an arrow of the machine");
        }
    }
}
