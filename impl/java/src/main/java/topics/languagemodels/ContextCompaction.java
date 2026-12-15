// Context compaction: a conversation fills a context window one turn at a time. Nothing is done
// until the window overflows and the oldest turns fall out; or, past a threshold, the old turns are
// replaced by a short summary; or only the stale tool results are cleared (context editing).
//
// No language model runs here. The summary is a stand-in: scriptedSummary keeps the turns the
// script flags as decisions, one short line each, and forgets the rest.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ContextCompaction {
    private ContextCompaction() {}

    /** One turn of the script. decision is the text of the decision it records, or null. */
    public record Turn(String kind, int tokens, String decision) {}

    /** Stand-in for a model writing a summary: one line of lineTokens tokens per decision kept. */
    private static int scriptedSummary(List<Integer> decisions, int lineTokens) {
        return lineTokens * decisions.size();
    }

    /** What the model would be sent: one slot per turn, holding the tokens that turn still costs. */
    public static final class Context {
        private final Tracer t;
        private final List<Turn> turns = new ArrayList<>();
        private final int window; // the most tokens the model can be sent
        private final int threshold; // compact when the context passes this
        private final int keepRecent; // the newest turns are never compacted
        private final int lineTokens;
        private final int placeholder; // what a cleared tool result still costs
        private final TracedArray slots;
        private final int[] held; // tokens each slot holds now
        private final List<List<Integer>> remembers = new ArrayList<>(); // the decisions each slot still carries
        private int oldest; // every slot before this one is empty
        private int folded = -1; // the last slot a summary has replaced
        private int total;
        private int lost; // decisions no longer anywhere in the context

        public Context(Json input, Tracer t) {
            this.t = t;
            for (Json item : input.get("turns").asList()) {
                String decision = item.has("decision") ? item.get("decision").asString() : null;
                turns.add(new Turn(item.get("kind").asString(), item.get("tokens").asInt(), decision));
            }
            window = input.get("window").asInt();
            threshold = input.get("threshold").asInt();
            keepRecent = input.get("keep_recent").asInt();
            lineTokens = input.get("summary_line_tokens").asInt();
            placeholder = input.get("placeholder_tokens").asInt();
            int n = turns.size();
            slots = t.array("context", new int[n]);
            slots.extent(0, n);
            held = new int[n];
            for (int i = 0; i < n; i++) {
                remembers.add(new ArrayList<>());
            }
        }

        public List<Turn> turns() {
            return turns;
        }

        public int window() {
            return window;
        }

        public int threshold() {
            return threshold;
        }

        public int[] held() {
            return held;
        }

        public int total() {
            return total;
        }

        public int lost() {
            return lost;
        }

        /** Turn i joins the context. */
        public void add(int i) {
            Turn turn = turns.get(i);
            held[i] = turn.tokens();
            total += turn.tokens();
            slots.set(i, turn.tokens());
            if (turn.decision() != null) {
                remembers.get(i).add(i);
                slots.mark(i, "done");
            } else if (turn.kind().equals("tool")) {
                slots.mark(i, "visited");
            }
        }

        /** Cut slot j down to keep tokens. */
        private void empty(int j, int keep) {
            total -= held[j] - keep;
            held[j] = keep;
            slots.set(j, keep);
            slots.mark(j, "rejected");
        }

        /** The decisions slot j carried are gone from the context. */
        private void forget(int j) {
            for (int d : remembers.get(j)) {
                lost++;
                t.note("Lost with turn " + d + ": \"" + turns.get(d).decision() + "\"");
            }
            remembers.set(j, new ArrayList<>());
        }

        /** Replace everything older than the last keepRecent turns by one summary block. */
        public boolean summarise(int i) {
            int cut = i - keepRecent; // the last slot to fold into the summary
            if (cut <= folded) {
                return false;
            }
            int before = total;
            List<Integer> decisions = new ArrayList<>();
            for (int j = oldest; j <= cut; j++) {
                decisions.addAll(remembers.get(j));
                remembers.set(j, new ArrayList<>());
                if (held[j] > 0) {
                    empty(j, 0);
                }
            }
            int size = scriptedSummary(decisions, lineTokens);
            if (size > 0) {
                held[cut] = size;
                total += size;
                remembers.set(cut, decisions);
                slots.set(cut, size);
                slots.mark(cut, "target");
            }
            oldest = cut;
            folded = cut;
            t.note("Over the threshold at " + before + " tokens: everything up to turn " + cut + " is replaced by a "
                    + "summary block of " + size + " tokens. Context is now " + total);
            return true;
        }

        /** Context editing: cut every tool result older than the last keepRecent turns down to a placeholder. */
        public boolean clearToolResults(int i) {
            int before = total;
            for (int j = oldest; j <= i - keepRecent; j++) {
                if (turns.get(j).kind().equals("tool") && held[j] > placeholder) {
                    empty(j, placeholder);
                    forget(j);
                }
            }
            if (total == before) {
                return false;
            }
            t.note("Over the threshold at " + before + " tokens: old tool results are cleared, the conversation "
                    + "stays. Context is now " + total);
            return true;
        }

        /** The window is full: the oldest slots fall out until the rest fits. */
        public boolean truncate(int i) {
            if (total <= window) {
                return false;
            }
            int before = total;
            while (total > window && oldest < i) {
                if (held[oldest] > 0) {
                    empty(oldest, 0);
                }
                forget(oldest);
                oldest++;
            }
            t.note(before + " tokens do not fit the window of " + window + ": the oldest turns are dropped. "
                    + "Context is now " + total);
            return true;
        }
    }

    /** Play the scripted conversation through the context window with the input's strategy. */
    public static Context converse(Json input, Tracer t) {
        String strategy = input.get("strategy").asString();
        Context context = new Context(input, t);
        List<String> series = strategy.equals("none")
                ? List.of("context", "window")
                : List.of("context", "threshold", "window");
        TracedPlot chart = t.plot("context size", series, "turn", "tokens");
        int decisions = 0;
        for (int i = 0; i < context.turns().size(); i++) {
            context.add(i);
            boolean isDecision = context.turns().get(i).decision() != null;
            if (isDecision) {
                decisions++;
            }
            chart.add("context", i, context.total());
            if (!strategy.equals("none")) {
                chart.add("threshold", i, context.threshold());
            }
            chart.add("window", i, context.window());
            boolean changed = false;
            if (strategy.equals("summarise") && context.total() > context.threshold()) {
                changed = context.summarise(i);
            } else if (strategy.equals("clear-tool-results") && context.total() > context.threshold()) {
                changed = context.clearToolResults(i);
            }
            if (context.truncate(i)) {
                changed = true;
            }
            if (changed) {
                chart.add("context", i + 0.5, context.total());
            }
            t.set("context tokens", context.total());
            if (isDecision || changed) {
                t.set("decisions kept", (decisions - context.lost()) + " of " + decisions);
            }
        }
        return context;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Tool result");
        t.legend("done", "Decision");
        t.legend("target", "Summary");
        t.legend("rejected", "Cleared or dropped");
        converse(input, t);
    }
}
