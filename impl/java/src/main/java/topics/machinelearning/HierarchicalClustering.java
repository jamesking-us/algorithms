// Hierarchical clustering: start with every point on its own and keep merging the two closest clusters.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class HierarchicalClustering {
    private HierarchicalClustering() {}

    private static final String LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    private static double squaredDistance(TracedPlane plane, int a, int b) {
        double dx = plane.x(a) - plane.x(b);
        double dy = plane.y(a) - plane.y(b);
        return dx * dx + dy * dy;
    }

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    public static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** Single linkage keeps the nearer of two distances, complete linkage the farther. */
    private static double linked(String linkage, double a, double b) {
        return linkage.equals("single") ? Math.min(a, b) : Math.max(a, b);
    }

    /** Whether a distance is a better witness than the best so far: nearer for single linkage, farther for complete. */
    private static boolean beats(String linkage, double distance, double best) {
        return linkage.equals("single") ? distance < best : distance > best;
    }

    /** The two points, one from each cluster, whose distance is the clusters' linkage distance. */
    private static int[] witnesses(TracedPlane plane, String linkage, List<Integer> first, List<Integer> second) {
        int[] best = {first.get(0), second.get(0)};
        double bestDistance = squaredDistance(plane, first.get(0), second.get(0));
        for (int p : first) {
            for (int q : second) {
                double distance = squaredDistance(plane, p, q);
                if (beats(linkage, distance, bestDistance)) {
                    best = new int[] {p, q};
                    bestDistance = distance;
                }
            }
        }
        return best;
    }

    /**
     * Merge clusters until {@code clusters} are left, and return them.
     *
     * <p>The table keeps the distance between every two clusters, in the row of the lower-numbered
     * one. When clusters i and j merge, the result takes row i, row j is emptied, and the new
     * cluster's distance to every other cluster comes from the two old ones (Lance-Williams).
     */
    public static List<List<Integer>> agglomerate(TracedPlane plane, TracedGrid table, TracedNodes tree, Tracer t,
            List<Integer> points, String linkage, int clusters) {
        int n = points.size();
        List<List<Integer>> members = new ArrayList<>();
        List<TracedNode> roots = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            members.add(new ArrayList<>(List.of(points.get(i))));
            roots.add(tree.create(1, LETTERS.substring(i, i + 1)));
        }
        boolean[] alive = new boolean[n];
        Arrays.fill(alive, true);

        // Measure every pair once. Distances are squared: squaring keeps their order, so every merge is the same.
        for (int i = 0; i < n; i++) {
            for (int j = i + 1; j < n; j++) {
                plane.pair(points.get(i), points.get(j));
                table.setReal(i, j, squaredDistance(plane, points.get(i), points.get(j)));
            }
        }

        int left = n;
        int merges = 0;
        while (left > clusters) {
            // The closest two clusters still alive; the first such pair in reading order wins a tie.
            int bestI = -1;
            int bestJ = -1;
            for (int i = 0; i < n; i++) {
                for (int j = i + 1; j < n; j++) {
                    if (alive[i] && alive[j] && (bestI < 0 || table.realValue(i, j) < table.realValue(bestI, bestJ))) {
                        bestI = i;
                        bestJ = j;
                    }
                }
            }
            double distance = table.getReal(bestI, bestJ);
            table.mark(bestI, bestJ, "path");
            t.set("merge distance", distance);
            int[] pair = witnesses(plane, linkage, members.get(bestI), members.get(bestJ));
            int p = pair[0];
            int q = pair[1];
            plane.pair(p, q);
            merges++;
            plane.path("merge " + merges,
                    List.of(new double[] {plane.x(p), plane.y(p)}, new double[] {plane.x(q), plane.y(q)}), false, null);

            TracedNode node = tree.create(members.get(bestI).size() + members.get(bestJ).size(), decimal(distance));
            node.setChild("a", roots.get(bestI));
            node.setChild("b", roots.get(bestJ));
            roots.set(bestI, node);
            roots.set(bestJ, null);
            members.get(bestI).addAll(members.get(bestJ));
            alive[bestJ] = false;
            left--;

            // The merged cluster's distance to each other cluster, then row and column j are no longer needed.
            for (int c = 0; c < n; c++) {
                if (alive[c] && c != bestI) {
                    double toI = table.getReal(Math.min(bestI, c), Math.max(bestI, c));
                    double toJ = table.getReal(Math.min(bestJ, c), Math.max(bestJ, c));
                    table.setReal(Math.min(bestI, c), Math.max(bestI, c), linked(linkage, toI, toJ));
                }
            }
            for (int c = 0; c < n; c++) {
                if (alive[c] || c == bestI) {
                    table.clear(Math.min(bestJ, c), Math.max(bestJ, c));
                }
            }
            table.mark(bestI, bestJ, "idle");
        }

        List<List<Integer>> result = new ArrayList<>();
        for (int i = 0; i < n; i++) {
            if (alive[i]) {
                for (int p : members.get(i)) {
                    plane.group(p, result.size());
                }
                result.add(members.get(i));
            }
        }
        return result;
    }

    public static void run(Json input, Tracer t) {
        t.legend("path", "Closest pair");
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<String> names = new ArrayList<>();
        for (Json at : input.get("points").asList()) {
            String name = LETTERS.substring(points.size(), points.size() + 1);
            points.add(plane.add(at.get(0).asDouble(), at.get(1).asDouble(), name, "dot"));
            names.add(name);
        }
        TracedGrid table = t.table("distances", names, names);
        TracedNodes tree = t.nodes("dendrogram", "tree");
        String linkage = input.get("linkage").asString();
        t.set("linkage", linkage);
        agglomerate(plane, table, tree, t, points, linkage, input.get("clusters").asInt());
    }
}
