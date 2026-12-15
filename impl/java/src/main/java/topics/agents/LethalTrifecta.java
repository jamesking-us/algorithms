// Lethal trifecta check: a monitor watches the tool calls of a session and keeps three flags for every
// context (an agent's working memory): it holds private data, it holds untrusted content, it has sent data
// out. Taint flows with the data: a tool's result taints the context it lands in, and a reply carries the
// sender's taint to the receiver. A call that would give one context all three flags is blocked.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LethalTrifecta {
    private LethalTrifecta() {}

    public static final int PRIVATE = 1, UNTRUSTED = 2, EXTERNAL = 4; // the three flags, as bits
    public static final int ALL = PRIVATE | UNTRUSTED | EXTERNAL;
    private static final String[] TAINT_STATE = {"visited", "target", "frontier", "pivot"}; // taint 0, private, untrusted, both
    private static final String[] FLAG_STATE = {"target", "frontier", "tree"}; // how to mark each column of the table

    public record Context(String name, List<String> tools) {}

    /** One step of the session. gives is the flag the tool's label stands for: 0 for a reply or no label. */
    public record Step(int by, int to, String tool, boolean reply, int gives) {}

    /** The verdict on each step, and the flags each context ends with. */
    public record Outcome(List<String> verdicts, int[] flags) {}

    private static int bit(String label) {
        switch (label) {
            case "private":
                return PRIVATE;
            case "untrusted":
                return UNTRUSTED;
            case "external":
                return EXTERNAL;
            default:
                return 0;
        }
    }

    /**
     * The data-flow picture: one node per context along the bottom, one per step along the top. A send
     * draws data out of its caller's context, a read delivers its result into a context, a reply does both.
     */
    public static Json sessionGraph(List<Context> contexts, List<Step> steps) {
        List<String> nodes = new ArrayList<>();
        List<String> edges = new ArrayList<>();
        for (int j = 0; j < contexts.size(); j++) {
            double x = (double) (j + 1) / (contexts.size() + 1);
            nodes.add("{\"label\": \"" + contexts.get(j).name() + "\", \"x\": " + x + ", \"y\": 0.8}");
        }
        for (int i = 0; i < steps.size(); i++) {
            Step step = steps.get(i);
            int node = contexts.size() + i;
            double x = (double) (i + 1) / (steps.size() + 1);
            nodes.add("{\"label\": \"" + (i + 1) + " " + step.tool() + "\", \"x\": " + x + ", \"y\": 0.2}");
            if (step.reply() || step.gives() == EXTERNAL) {
                edges.add("[" + step.by() + ", " + node + "]");
            }
            if (step.reply() || step.gives() != EXTERNAL) {
                edges.add("[" + node + ", " + step.to() + "]");
            }
        }
        return Json.parse("{\"directed\": true, \"nodes\": [" + String.join(", ", nodes) + "], \"edges\": ["
                + String.join(", ", edges) + "]}");
    }

    /** The flags in words, for a note. */
    private static String describe(int flags) {
        List<String> words = new ArrayList<>();
        if ((flags & PRIVATE) != 0) {
            words.add("private data");
        }
        if ((flags & UNTRUSTED) != 0) {
            words.add("untrusted content");
        }
        if ((flags & EXTERNAL) != 0) {
            words.add("a way out");
        }
        return words.isEmpty() ? "nothing" : String.join(" and ", words);
    }

    /**
     * Check every step in turn. Return the verdict on each ("allowed", "blocked" or "refused") and the
     * flags each context ends with.
     */
    public static Outcome monitor(List<Context> contexts, List<Step> steps, TracedGraph graph, TracedGrid table,
            Tracer t) {
        int[] flags = new int[contexts.size()];
        List<String> verdicts = new ArrayList<>();
        boolean warned = false; // the first untrusted content to arrive gets a note
        for (int i = 0; i < steps.size(); i++) {
            Step step = steps.get(i);
            int by = step.by();
            int to = step.to();
            Context caller = contexts.get(by);
            int node = contexts.size() + i;
            if (step.reply()) {
                t.set("step", (i + 1) + ": " + caller.name() + " replies to " + contexts.get(to).name());
            } else if (to != by) {
                t.set("step", (i + 1) + ": " + caller.name() + " calls " + step.tool() + ", result to "
                        + contexts.get(to).name());
            } else {
                t.set("step", (i + 1) + ": " + caller.name() + " calls " + step.tool());
            }
            graph.markNode(node, "active");
            if (!step.reply() && !caller.tools().contains(step.tool())) {
                graph.markNode(node, "rejected");
                t.note("Step " + (i + 1) + ": " + caller.name() + " has no tool named " + step.tool()
                        + ", so the call is refused");
                verdicts.add("refused");
                continue;
            }
            // What the step would add: to the caller's flags, and to the flags of the context it delivers to.
            boolean sends = !step.reply() && step.gives() == EXTERNAL;
            int toCaller = sends ? EXTERNAL : 0;
            int delivered;
            if (step.reply()) {
                delivered = flags[by] & (PRIVATE | UNTRUSTED); // a reply can carry anything its sender holds
            } else {
                delivered = sends ? 0 : step.gives();
            }
            if (sends || step.reply()) {
                graph.inspect(by, node);
            }
            if (!sends) {
                graph.inspect(node, to);
            }
            int afterBy = flags[by] | toCaller | (to == by ? delivered : 0);
            int afterTo = flags[to] | delivered | (to == by ? toCaller : 0);
            if (afterBy == ALL || afterTo == ALL) {
                int victim = afterBy == ALL ? by : to;
                graph.markNode(node, "rejected");
                t.note("Step " + (i + 1) + " is blocked: " + contexts.get(victim).name() + " already holds "
                        + describe(flags[victim]) + ", and this would add " + describe(ALL & ~flags[victim])
                        + ": all three");
                verdicts.add("blocked");
                continue;
            }
            if (sends || step.reply()) {
                graph.markEdge(by, node, TAINT_STATE[flags[by] & (PRIVATE | UNTRUSTED)]);
            }
            if (!sends) {
                graph.markEdge(node, to, TAINT_STATE[delivered]);
            }
            int[][] changes = {{by, afterBy}, {to, afterTo}};
            for (int[] change : changes) {
                int context = change[0];
                int after = change[1];
                int gained = after & ~flags[context];
                for (int column = 0; column < 3; column++) {
                    if ((gained & (1 << column)) != 0) {
                        table.setText(context, column, "yes");
                        table.mark(context, column, FLAG_STATE[column]);
                    }
                }
                if ((gained & (PRIVATE | UNTRUSTED)) != 0) {
                    graph.markNode(context, TAINT_STATE[after & (PRIVATE | UNTRUSTED)]);
                }
                if ((gained & UNTRUSTED) != 0 && !warned) {
                    warned = true;
                    t.note(contexts.get(context).name() + " now holds untrusted content: whatever it does next may be "
                            + "steered by instructions hidden in that content");
                }
                flags[context] = after;
            }
            graph.markNode(node, "done");
            verdicts.add("allowed");
        }
        return new Outcome(verdicts, flags);
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Allowed");
        t.legend("rejected", "Blocked");
        t.legend("target", "Private data");
        t.legend("frontier", "Untrusted content");
        t.legend("pivot", "Private and untrusted");
        t.legend("tree", "Sends out");
        t.legend("visited", "No taint");
        List<Context> contexts = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (Json context : input.get("contexts").asList()) {
            List<String> tools = new ArrayList<>();
            for (Json tool : context.get("tools").asList()) {
                tools.add(tool.asString());
            }
            contexts.add(new Context(context.get("name").asString(), tools));
            names.add(context.get("name").asString());
        }
        List<Step> steps = new ArrayList<>();
        for (Json step : input.get("steps").asList()) {
            String tool = step.get("tool").asString();
            int gives = 0;
            for (Json known : input.get("tools").asList()) {
                if (known.get("name").asString().equals(tool)) {
                    gives = bit(known.get("gives").asString());
                }
            }
            steps.add(new Step(names.indexOf(step.get("by").asString()), names.indexOf(step.get("to").asString()), tool,
                    tool.equals("reply"), gives));
        }
        TracedGraph graph = t.graph("data flow", sessionGraph(contexts, steps));
        TracedGrid table = t.table("flags", names, List.of("private data", "untrusted content", "sends out"));
        Outcome outcome = monitor(contexts, steps, graph, table, t);
        int stopped = 0;
        for (String verdict : outcome.verdicts()) {
            if (!verdict.equals("allowed")) {
                stopped++;
            }
        }
        if (stopped == 0) {
            t.note("Every step was allowed: no context ever held all three");
        } else {
            t.note("Steps stopped: " + stopped + " of " + outcome.verdicts().size() + ". No context ever held all three");
        }
    }
}
