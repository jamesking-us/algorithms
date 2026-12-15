// Maximal marginal relevance: rerank retrieved candidates so that the picks are relevant to the
// query but not copies of each other. Each pick maximises lambda x relevance minus (1 - lambda) x
// similarity to the most similar candidate already picked.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MaximalMarginalRelevance {
    private MaximalMarginalRelevance() {}

    private static final String NAMES = "ABCDEFGHIJKLMNOP";
    private static final int RELEVANCE = 0, REPEAT = 1, SCORE = 2, PICK = 3;

    /** 1 for two points in the same place, falling towards 0 as they move apart: 1 / (1 + distance squared). */
    public static double similarity(TracedPlane plane, int a, int b) {
        double dx = plane.x(a) - plane.x(b);
        double dy = plane.y(a) - plane.y(b);
        return 1.0 / (1.0 + dx * dx + dy * dy);
    }

    /**
     * Pick k candidates one at a time, each the best trade of relevance against repeating an earlier pick.
     *
     * <p>{@code weight} is lambda: 1 ranks by relevance alone, 0 by difference from the earlier picks alone.
     * Of two candidates with equal scores the earlier is picked.
     */
    public static List<Integer> rerank(TracedPlane plane, TracedGrid table, int query, List<Integer> points, double weight, int k) {
        List<Double> relevance = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            plane.pair(query, points.get(i));
            relevance.add(similarity(plane, query, points.get(i)));
            table.setReal(i, RELEVANCE, relevance.get(i));
        }

        List<Integer> picked = new ArrayList<>();
        boolean[] taken = new boolean[points.size()];
        while (picked.size() < k && picked.size() < points.size()) {
            int best = -1;
            double bestScore = 0.0;
            for (int i = 0; i < points.size(); i++) {
                if (taken[i]) {
                    continue;
                }
                // How much candidate i repeats what is already picked: its similarity to the closest pick.
                double repeat = 0.0;
                int closest = -1;
                for (int p : picked) {
                    double s = similarity(plane, points.get(i), points.get(p));
                    if (closest < 0 || s > repeat) {
                        repeat = s;
                        closest = p;
                    }
                }
                if (closest >= 0) {
                    plane.pair(points.get(i), points.get(closest));
                    table.setReal(i, REPEAT, repeat);
                }
                double score = weight * relevance.get(i) - (1.0 - weight) * repeat;
                table.setReal(i, SCORE, score);
                if (best < 0 || score > bestScore) {
                    best = i;
                    bestScore = score;
                }
            }
            picked.add(best);
            taken[best] = true;
            plane.mark(points.get(best), "path");
            table.set(best, PICK, picked.size());
            table.mark(best, PICK, "path");
        }
        return picked;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("candidates", input.get("plane"));
        List<Json> candidates = input.get("candidates").asList();
        int count = candidates.size();
        List<String> rows = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            rows.add(String.valueOf(NAMES.charAt(i)));
        }
        TracedGrid table = t.table("scores", rows, List.of("relevance", "repeats a pick", "score", "pick"));
        t.legend("path", "Picked");
        t.legend("target", "Query");
        List<Integer> points = new ArrayList<>();
        for (int i = 0; i < count; i++) {
            points.add(plane.add(candidates.get(i).get(0).asDouble(), candidates.get(i).get(1).asDouble(), rows.get(i), "dot"));
        }
        Json at = input.get("query");
        int query = plane.add(at.get(0).asDouble(), at.get(1).asDouble(), "q", "diamond");
        plane.mark(query, "target");
        double weight = input.get("lambda").asDouble();
        int k = input.get("k").asInt();
        t.set("lambda", weight);
        t.set("k", k);
        List<Integer> picked = rerank(plane, table, query, points, weight, k);
        List<String> names = new ArrayList<>();
        for (int i : picked) {
            names.add(rows.get(i));
        }
        t.set("picks", String.join(", ", names));
    }
}
