// Prompt chaining: a fixed sequence of model calls, each working on the output of the one before, with a
// check written in ordinary code (a gate) after every step. A failed gate stops the chain, so the later
// steps are never paid for. The model calls here are stand-ins: simple rules on the words of the text.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

public final class PromptChaining {
    private PromptChaining() {}

    private static final int IN = 0, OUT = 1, GATE = 2; // the columns of the calls table

    /**
     * One step of the chain. op is what the stand-in call does ("first", "upper", "append", "drop" or
     * "swap"), and gate the check after it ("max", "min", "has", "lacks" or "none").
     */
    public record Step(String op, int n, String text, String to, String gate, int gateN, String gateWord) {}

    /** The step whose gate failed (0 if none did), the text at the end, and the tokens used. */
    public record Outcome(int stopped, String output, int tokens) {}

    private static List<String> split(String text) {
        List<String> words = new ArrayList<>();
        for (String word : text.split(" ")) {
            if (!word.isEmpty()) {
                words.add(word);
            }
        }
        return words;
    }

    /** The stand-in for one model call: apply the step's rule to the words of the text. */
    public static String scriptedStep(Step step, String text) {
        List<String> words = split(text);
        switch (step.op()) {
            case "first" -> { // keep the first n words, as a crude summary
                if (words.size() > step.n()) {
                    words = new ArrayList<>(words.subList(0, step.n()));
                }
            }
            case "upper" -> words.replaceAll(word -> word.toUpperCase(Locale.ROOT)); // capitals, as a headline
            case "append" -> words.addAll(split(step.text())); // add fixed words at the end
            case "drop" -> words.removeIf(word -> word.equals(step.text())); // remove every copy of a word
            case "swap" -> words.replaceAll(word -> word.equals(step.text()) ? step.to() : word); // replace a word
            default -> { }
        }
        return String.join(" ", words);
    }

    /** The check after a step: plain code, not a model. */
    public static boolean gatePasses(Step step, String text) {
        List<String> words = split(text);
        return switch (step.gate()) {
            case "max" -> words.size() <= step.gateN();
            case "min" -> words.size() >= step.gateN();
            case "has" -> words.contains(step.gateWord());
            case "lacks" -> !words.contains(step.gateWord());
            default -> true; // "none": no check
        };
    }

    /** A gate as a few words, to label the edge it guards. */
    private static String gateText(Step step) {
        return switch (step.gate()) {
            case "max" -> "at most " + step.gateN() + " words";
            case "min" -> "at least " + step.gateN() + " words";
            case "has" -> "has " + step.gateWord();
            case "lacks" -> "no " + step.gateWord();
            default -> "no check";
        };
    }

    /**
     * Run the chain on the text in data. Node 0 of the graph is the input, node k the k-th step and the
     * last node the output. The tokens used are the words read plus the words written, over the calls made.
     */
    public static Outcome promptChain(TracedGraph g, TracedText data, TracedGrid calls, Tracer t, List<Step> steps) {
        int n = steps.size();
        for (int k = 0; k < n; k++) {
            g.labelEdge(k + 1, k + 2, gateText(steps.get(k)));
        }
        g.markNode(0, "done");
        int tokens = 0;
        for (int k = 0; k < n; k++) {
            int node = k + 1;
            g.markEdge(node - 1, node, "path");
            g.markNode(node, "active");
            String before = data.toString();
            String after = scriptedStep(steps.get(k), before);
            data.splice(0, before.length(), after);
            int row = calls.addRow(g.label(node));
            int read = split(before).size();
            int written = split(after).size();
            calls.set(row, IN, read);
            calls.set(row, OUT, written);
            tokens += read + written;
            t.set("tokens used", tokens);
            if (!gatePasses(steps.get(k), after)) {
                calls.setText(row, GATE, "fail");
                calls.mark(row, GATE, "rejected");
                g.markNode(node, "rejected");
                g.markEdge(node, node + 1, "rejected");
                int skipped = n - node;
                if (skipped == 0) {
                    t.note("The gate after " + g.label(node) + " fails (" + gateText(steps.get(k)) + "): nothing is delivered");
                } else {
                    t.note("The gate after " + g.label(node) + " fails (" + gateText(steps.get(k)) + "): the chain stops, and the "
                            + skipped + " later " + (skipped == 1 ? "step is" : "steps are") + " never called");
                }
                return new Outcome(node, after, tokens);
            }
            calls.setText(row, GATE, "ok");
            calls.mark(row, GATE, "done");
            g.markNode(node, "done");
        }
        g.markEdge(n, n + 1, "path");
        g.markNode(n + 1, "done");
        return new Outcome(0, data.toString(), tokens);
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Running");
        t.legend("done", "Passed");
        t.legend("rejected", "Stopped at the gate");
        t.legend("path", "Handed on");
        TracedGraph g = t.graph("chain", input.get("graph"));
        TracedText data = t.text("data", input.get("text").asString());
        TracedGrid calls = t.table("calls", List.of(), List.of("in", "out", "gate"));
        List<Step> steps = new ArrayList<>();
        for (Json step : input.get("steps").asList()) {
            steps.add(new Step(step.get("op").asString(), step.get("n").asInt(), step.get("text").asString(),
                    step.get("to").asString(), step.get("gate").asString(), step.get("gate_n").asInt(),
                    step.get("gate_word").asString()));
        }
        promptChain(g, data, calls, t, steps);
    }
}
