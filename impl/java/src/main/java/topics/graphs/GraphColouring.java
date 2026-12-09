// Graph colouring: give each node the smallest colour no neighbour has, and see how much the order matters.
package topics.graphs;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.Arrays;
import java.util.stream.IntStream;

public final class GraphColouring {
    private GraphColouring() {}

    /**
     * Colour the nodes one at a time in the given order. Colours are numbered from 1.
     * Returns the colour of each node. `name` labels the order on screen.
     */
    public static int[] greedyColouring(TracedGraph g, Tracer t, int[] order, String name) {
        int[] colour = new int[g.size()]; // 0: not coloured yet
        int used = 0;
        // takenBy[c] == u means a neighbour of u has colour c. One array serves every node without being cleared.
        int[] takenBy = new int[g.size() + 2];
        Arrays.fill(takenBy, -1);
        TracedList coloured = t.list(name, "g");
        for (int u : order) {
            g.markNode(u, "active");
            for (int v : g.neighbors(u)) {
                takenBy[colour[v]] = u;
            }
            int c = 1;
            while (takenBy[c] == u) {
                c++;
            }
            colour[u] = c;
            g.setValue(u, c);
            g.markNode(u, "done");
            coloured.append(u);
            if (c > used) {
                used = c;
                t.set("colours, " + name, used);
            }
        }
        return colour;
    }

    /** The nodes sorted by how many neighbours they have, most first. Ties keep their numbering. */
    public static int[] largestDegreeFirst(TracedGraph g) {
        int[] degree = new int[g.size()];
        for (TracedGraph.Edge edge : g.edges()) {
            degree[edge.u()]++;
            degree[edge.v()]++;
        }
        // Sorting boxed values is stable.
        return IntStream.range(0, g.size()).boxed()
                .sorted((a, b) -> Integer.compare(degree[b], degree[a]))
                .mapToInt(Integer::intValue).toArray();
    }

    public static void run(Json input, Tracer t) {
        TracedGraph g = t.graph("g", input.get("graph"));
        greedyColouring(g, t, input.get("order").asIntArray(), "given order");

        t.note("The same graph again, this time colouring the nodes with the most neighbours first");
        for (int u = 0; u < g.size(); u++) {
            g.clearValue(u);
            g.markNode(u, "idle");
        }
        greedyColouring(g, t, largestDegreeFirst(g), "degree order");
    }
}
