// Dataflow analysis (reaching definitions): for every block of a control-flow graph, work out which
// assignments made earlier may still be in force when control arrives there, by passing sets along the
// edges until nothing changes.
package topics.developertools;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedGrid;
import algoviz.TracedQueue;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class DataflowAnalysis {
    private DataflowAnalysis() {}

    /** Whether definition d is in a set. A set is one integer with bit d set when d is in it. */
    private static boolean has(int set, int d) {
        return (set >> d & 1) != 0;
    }

    /**
     * Blocks of straight-line code joined by jumps, and the definitions (assignments) inside them.
     *
     * <p>gen[b] holds the definitions block b makes that are still in force at its end;
     * kill[b] holds every other definition of a variable that b assigns.
     */
    public static final class ReachingDefinitions {
        private final TracedGraph graph;
        private final Tracer t;
        private final int count;
        private final String[] name;
        private final String[] variable;
        final int[] gen;
        final int[] kill;
        private final List<List<Integer>> predecessors = new ArrayList<>();
        final int[] into; // IN: the definitions that may reach the start of each block
        final int[] out; // OUT: those that may reach its end
        private final TracedGrid table;

        public ReachingDefinitions(TracedGraph graph, Json definitions, Tracer t) {
            this.graph = graph;
            this.t = t;
            int blocks = graph.size();
            count = definitions.size();
            name = new String[count];
            variable = new String[count];
            int[] home = new int[count]; // the block each definition is in
            for (int d = 0; d < count; d++) {
                name[d] = "d" + (d + 1);
                variable[d] = definitions.get(d).get("variable").asString();
                home[d] = definitions.get(d).get("block").asInt();
            }
            gen = new int[blocks];
            kill = new int[blocks];
            for (int d = 0; d < count; d++) {
                int block = home[d];
                for (int other = 0; other < count; other++) {
                    if (other != d && variable[other].equals(variable[d])) {
                        if (home[other] != block) {
                            kill[block] |= 1 << other;
                        } else if (other < d) {
                            gen[block] &= ~(1 << other); // overwritten later in the same block
                        }
                    }
                }
                gen[block] |= 1 << d;
            }
            for (int block = 0; block < blocks; block++) {
                predecessors.add(new ArrayList<>());
            }
            for (TracedGraph.Edge edge : graph.edges()) {
                predecessors.get(edge.v()).add(edge.u());
            }
            into = new int[blocks];
            out = new int[blocks];

            List<String> rows = new ArrayList<>();
            for (int block = 0; block < blocks; block++) {
                rows.add("IN " + graph.label(block));
                rows.add("OUT " + graph.label(block));
            }
            List<String> columns = new ArrayList<>();
            for (int d = 0; d < count; d++) {
                columns.add(name[d] + ": " + definitions.get(d).get("text").asString());
            }
            table = t.table("sets", rows, columns);
            for (int block = 0; block < blocks; block++) {
                for (int d = 0; d < count; d++) {
                    if (has(gen[block], d)) {
                        table.setText(2 * block + 1, d, "gen");
                    } else if (has(kill[block], d)) {
                        table.setText(2 * block + 1, d, "kill");
                        table.mark(2 * block + 1, d, "rejected");
                    }
                }
            }
        }

        /** Mark the definitions that have just joined a set. */
        private void show(int row, int before, int after) {
            for (int d = 0; d < count; d++) {
                if (has(after, d) && !has(before, d)) {
                    table.mark(row, d, "done");
                }
            }
        }

        /**
         * Process blocks from a worklist until no set changes. Returns how many times a block was processed.
         *
         * <p>IN[b] is the union of OUT over b's predecessors, and OUT[b] = gen[b] | (IN[b] &amp; ~kill[b]). When
         * OUT[b] grows, every successor of b has to be looked at again.
         */
        public int analyse() {
            TracedQueue worklist = t.queue("worklist", "cfg");
            boolean[] queued = new boolean[graph.size()];
            boolean[] seen = new boolean[graph.size()];
            for (int block = 0; block < graph.size(); block++) {
                queued[block] = true;
                worklist.push(block);
            }
            int processed = 0;
            while (!worklist.isEmpty()) {
                int block = worklist.pop();
                queued[block] = false;
                processed++;
                t.set("blocks processed", processed);
                if (seen[block]) {
                    t.note(graph.label(block) + " again: the OUT set of a block that leads here has grown since "
                            + "it was last processed");
                }
                seen[block] = true;
                graph.markNode(block, "active");

                int arriving = 0;
                for (int predecessor : predecessors.get(block)) {
                    graph.inspect(predecessor, block);
                    arriving |= out[predecessor];
                }
                show(2 * block, into[block], arriving);
                into[block] = arriving;

                int leaving = gen[block] | (arriving & ~kill[block]);
                if (leaving != out[block]) {
                    show(2 * block + 1, out[block], leaving);
                    out[block] = leaving;
                    for (int successor : graph.neighbors(block)) {
                        if (!queued[successor]) {
                            queued[successor] = true;
                            worklist.push(successor);
                        }
                    }
                }
                graph.markNode(block, "visited");
            }
            return processed;
        }

        /** Which definitions of each variable may reach the start of a block, in words. */
        public String describe(int block) {
            List<String> parts = new ArrayList<>();
            boolean[] listed = new boolean[count];
            for (int d = 0; d < count; d++) {
                if (listed[d]) {
                    continue;
                }
                List<String> names = new ArrayList<>();
                for (int other = d; other < count; other++) {
                    if (variable[other].equals(variable[d])) {
                        listed[other] = true;
                        if (has(into[block], other)) {
                            names.add(name[other]);
                        }
                    }
                }
                parts.add(names.isEmpty()
                        ? "no definition of " + variable[d]
                        : variable[d] + " from " + String.join(" or ", names));
            }
            return "At the start of " + graph.label(block) + ": " + String.join("; ", parts);
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "In the set");
        t.legend("rejected", "Killed by this block");
        TracedGraph graph = t.graph("cfg", input.get("cfg"));
        ReachingDefinitions analysis = new ReachingDefinitions(graph, input.get("definitions"), t);
        analysis.analyse();
        t.note(analysis.describe(graph.size() - 1));
    }
}
