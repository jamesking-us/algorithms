// Orchestrator and workers: a lead agent splits a task into subtasks and hands each to a worker. A
// worker reads its material in a context of its own and sends back only a short summary, so the lead's
// context grows by the summaries and not by the reading. Beside them, one agent that does all the
// reading itself. Nothing here calls a model: the plan and every size, in tokens, come from the input.
package topics.agents;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class OrchestratorWorkers {
    private OrchestratorWorkers() {}

    private static final int LEAD = 0; // node 0 of the graph and row 0 of the table; worker w is node w and row w
    private static final int TOKENS = 0; // the only column of the table

    /**
     * What one worker is given: the tokens in the lead's brief, in each document it must read, and in the
     * summary it sends back.
     */
    public record Subtask(int brief, int[] documents, int summary) {}

    /** The context size of every agent, and whether it has outgrown the context window. */
    private static final class Contexts {
        private final TracedGrid table;
        private final int window;
        final int[] size;

        Contexts(TracedGrid table, int window) {
            this.table = table;
            this.window = window;
            size = new int[table.rows()];
        }

        /** Add tokens to one agent's context. */
        void grow(int row, int tokens) {
            size[row] += tokens;
            table.set(row, TOKENS, size[row]);
            if (size[row] > window && size[row] - tokens <= window) {
                table.mark(row, TOKENS, "rejected"); // it no longer fits in the window
            }
        }
    }

    /**
     * Run the lead and its workers, and the solo agent beside them. Subtask w - 1 goes to worker w. Every
     * worker starts with overhead tokens of instructions. Return the final context sizes: the lead, each
     * worker, then the solo agent.
     */
    public static int[] orchestrate(TracedGraph g, TracedGrid table, Tracer t, int task, int window, int overhead,
            List<Subtask> subtasks, int answer) {
        int m = subtasks.size();
        int solo = m + 1; // the row of the agent that works alone
        Contexts contexts = new Contexts(table, window);
        t.set("context window", window);
        g.markNode(LEAD, "active");
        contexts.grow(LEAD, task);
        contexts.grow(solo, task);
        for (int w = 1; w <= m; w++) {
            Subtask subtask = subtasks.get(w - 1);
            contexts.grow(LEAD, subtask.brief()); // what the lead writes stays in its own context
            g.labelEdge(LEAD, w, "brief " + subtask.brief());
            g.markNode(w, "active");
            contexts.grow(w, overhead + subtask.brief());
            for (int document : subtask.documents()) {
                contexts.grow(w, document); // the reading lands in the worker's context only
                contexts.grow(solo, document);
            }
            contexts.grow(w, subtask.summary());
            g.labelEdge(LEAD, w, "summary " + subtask.summary());
            contexts.grow(LEAD, subtask.summary()); // all the lead ever sees of the reading
            if (contexts.size[w] > window) {
                g.markNode(w, "rejected");
                t.note(g.label(w) + " needs " + contexts.size[w] + " tokens, more than the window of " + window
                        + ": this subtask is too big for one worker and should be split again");
            } else {
                g.markNode(w, "done");
            }
        }
        contexts.grow(LEAD, answer);
        contexts.grow(solo, answer);
        g.markNode(LEAD, contexts.size[LEAD] > window ? "rejected" : "done");
        return contexts.size;
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Working");
        t.legend("done", "Finished");
        t.legend("rejected", "Over the window");
        TracedGraph g = t.graph("team", input.get("graph"));
        List<String> rows = new ArrayList<>();
        for (int v = 0; v < g.size(); v++) {
            rows.add(g.label(v));
        }
        rows.add("solo agent");
        TracedGrid table = t.table("context", rows, List.of("tokens"));
        List<Subtask> subtasks = new ArrayList<>();
        for (Json subtask : input.get("subtasks").asList()) {
            subtasks.add(new Subtask(subtask.get("brief").asInt(), subtask.get("documents").asIntArray(),
                    subtask.get("summary").asInt()));
        }
        int window = input.get("window").asInt();
        int[] sizes = orchestrate(g, table, t, input.get("task").asInt(), window, input.get("overhead").asInt(), subtasks,
                input.get("answer").asInt());
        int lead = sizes[LEAD];
        int solo = sizes[sizes.length - 1];
        int total = 0;
        for (int k = 0; k + 1 < sizes.length; k++) {
            total += sizes[k];
        }
        String verdict;
        if (lead > window) {
            verdict = "both are over the window of " + window;
        } else if (solo > window) {
            verdict = "only the lead fits the window of " + window;
        } else {
            verdict = "both fit the window of " + window;
        }
        t.note("The lead ends with " + lead + " tokens in its context, and one agent doing all the reading itself with " + solo
                + ": " + verdict);
        t.note("Isolation is not free: the lead and its workers held " + total + " tokens between them, the solo agent " + solo);
    }
}
