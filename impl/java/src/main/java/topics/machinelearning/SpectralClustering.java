// Spectral clustering: split a similarity graph in two by the signs of its Fiedler vector.
//
// Join every point to its k nearest neighbours. The graph Laplacian L = D - W (degrees on the diagonal, minus
// one for every edge) measures how much a labelling of the nodes changes across edges: x . L x is the sum of
// (x_i - x_j)^2 over the edges. The constant vector scores 0. The unit vector at right angles to it with the
// smallest score, the Fiedler vector, changes as little as possible along edges, so it is high on one tightly
// linked part of the graph and low on the other, and its signs cut the graph where few edges cross. Power
// iteration finds it: multiplying by c I - L, with c at least the largest eigenvalue of L, makes it the
// direction that grows fastest once the constant direction is taken out at every step.
package topics.machinelearning;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGraph;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.List;

public final class SpectralClustering {
    private SpectralClustering() {}

    /**
     * Edges {i, j}, i &lt; j, wherever j is among the k nearest points of i or i among those of j. Ties in
     * distance go to the point that comes first.
     */
    public static List<int[]> nearestNeighbourEdges(List<double[]> points, int k) {
        int n = points.size();
        boolean[][] linked = new boolean[n][n];
        for (int i = 0; i < n; i++) {
            List<double[]> order = new ArrayList<>(); // {squared distance, point}
            for (int j = 0; j < n; j++) {
                if (j != i) {
                    double dx = points.get(i)[0] - points.get(j)[0];
                    double dy = points.get(i)[1] - points.get(j)[1];
                    order.add(new double[] {dx * dx + dy * dy, j});
                }
            }
            order.sort(Comparator.<double[]>comparingDouble(e -> e[0]).thenComparingDouble(e -> e[1]));
            for (int m = 0; m < Math.min(k, order.size()); m++) {
                int j = (int) order.get(m)[1];
                linked[i][j] = true;
                linked[j][i] = true;
            }
        }
        List<int[]> edges = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                if (linked[i][j]) {
                    edges.add(new int[] {i, j});
                }
            }
        }
        return edges;
    }

    /** Take out the constant direction (subtract the mean) and scale to length 1. */
    private static void deflateAndNormalise(double[] v) {
        double mean = 0.0;
        for (double x : v) {
            mean += x;
        }
        mean /= v.length;
        double length = 0.0;
        for (int i = 0; i < v.length; i++) {
            v[i] -= mean;
            length += v[i] * v[i];
        }
        length = Math.sqrt(length);
        if (length > 0.0) {
            for (int i = 0; i < v.length; i++) {
                v[i] /= length;
            }
        }
    }

    /** v . L v for a unit vector v: the sum of (v_i - v_j)^2 over the edges, the cut this labelling makes. */
    public static double rayleigh(double[] v, List<int[]> edges) {
        double total = 0.0;
        for (int[] e : edges) {
            double d = v[e[0]] - v[e[1]];
            total += d * d;
        }
        return total;
    }

    private static void show(TracedGraph graph, TracedPlot chart, Tracer t, double[] v, List<int[]> edges, int iteration) {
        t.set("iteration", iteration);
        for (int i = 0; i < v.length; i++) {
            graph.setValue(i, v[i]);
        }
        double estimate = rayleigh(v, edges);
        t.set("v . L v", estimate);
        chart.add("v . L v", iteration, estimate);
    }

    /**
     * Power iteration with c I - L, keeping the vector at right angles to the constant vector. The first
     * {@code shown} multiplications are shown, then one in {@code every}, and the last.
     */
    public static double[] fiedlerVector(TracedGraph graph, TracedPlot chart, Tracer t, long seed, int maxIterations,
            int shown, int every, double tolerance) {
        int n = graph.size();
        List<int[]> edges = new ArrayList<>();
        for (TracedGraph.Edge e : graph.edges()) {
            edges.add(new int[] {e.u(), e.v()});
        }
        List<List<Integer>> neighbours = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            neighbours.add(new ArrayList<>());
        }
        for (int[] e : edges) {
            neighbours.get(e[0]).add(e[1]);
            neighbours.get(e[1]).add(e[0]);
        }
        double shift = 0.0; // c = twice the largest degree: no eigenvalue of L is larger
        for (int i = 0; i < n; i++) {
            shift = Math.max(shift, 2.0 * neighbours.get(i).size());
        }
        t.set("c", shift);
        Prng prng = new Prng(seed);
        double[] v = new double[n];
        for (int i = 0; i < n; i++) {
            v[i] = 2.0 * prng.nextDouble() - 1.0;
        }
        deflateAndNormalise(v);
        show(graph, chart, t, v, edges, 0);
        int iteration = 0;
        while (iteration < maxIterations) {
            iteration++;
            double[] next = new double[n];
            for (int i = 0; i < n; i++) {
                double total = (shift - neighbours.get(i).size()) * v[i]; // (c I - L) v, one row at a time
                for (int j : neighbours.get(i)) {
                    total += v[j];
                }
                next[i] = total;
            }
            deflateAndNormalise(next);
            double change = 0.0;
            for (int i = 0; i < n; i++) {
                change += (next[i] - v[i]) * (next[i] - v[i]);
            }
            v = next;
            boolean settled = change < tolerance * tolerance;
            if (iteration <= shown || iteration % every == 0 || settled || iteration == maxIterations) {
                show(graph, chart, t, v, edges, iteration);
            }
            if (settled) {
                break;
            }
            if (iteration == shown && shown < maxIterations) {
                t.note("Skipping ahead: showing one multiplication in " + every);
            }
        }
        return v;
    }

    /** Cluster 1 where the Fiedler vector is at least 0, cluster 2 where it is negative; mark the edges cut. */
    public static int[] split(TracedGraph graph, Tracer t, double[] v) {
        int[] side = new int[v.length];
        for (int i = 0; i < v.length; i++) {
            side[i] = v[i] >= 0.0 ? 0 : 1;
        }
        for (int i = 0; i < v.length; i++) {
            graph.markNode(i, side[i] == 0 ? "visited" : "done");
        }
        int cut = 0;
        for (TracedGraph.Edge e : graph.edges()) {
            if (side[e.u()] != side[e.v()]) {
                graph.markEdge(e.u(), e.v(), "rejected");
                cut++;
            }
        }
        t.set("edges cut", cut);
        return side;
    }

    public static void run(Json input, Tracer t) {
        t.legend("visited", "Cluster 1");
        t.legend("done", "Cluster 2");
        t.legend("rejected", "Cut");
        Json box = input.get("plane");
        List<double[]> points = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            points.add(new double[] {item.get(0).asDouble(), item.get(1).asDouble()});
        }
        List<int[]> edges = nearestNeighbourEdges(points, input.get("k").asInt());
        double xMin = box.get("x_min").asDouble();
        double yMax = box.get("y_max").asDouble();
        double width = box.get("x_max").asDouble() - xMin;
        double height = yMax - box.get("y_min").asDouble();
        List<String> nodes = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            double x = (points.get(i)[0] - xMin) / width;
            double y = (yMax - points.get(i)[1]) / height;
            nodes.add("{\"label\": \"" + (char) ('A' + i) + "\", \"x\": " + x + ", \"y\": " + y + "}");
        }
        List<String> links = new ArrayList<>();
        for (int[] e : edges) {
            links.add("[" + e[0] + ", " + e[1] + "]");
        }
        TracedGraph graph = t.graph("neighbours", Json.parse("{\"directed\": false, \"nodes\": [" + String.join(", ", nodes)
                + "], \"edges\": [" + String.join(", ", links) + "]}"));
        TracedPlot chart = t.plot("cut size", List.of("v . L v"), "iteration", "v . L v");
        double[] v = fiedlerVector(graph, chart, t, input.get("seed").asLong(), input.get("max_iterations").asInt(),
                input.get("shown").asInt(), input.get("every").asInt(), input.get("tolerance").asDouble());
        split(graph, t, v);
    }
}
