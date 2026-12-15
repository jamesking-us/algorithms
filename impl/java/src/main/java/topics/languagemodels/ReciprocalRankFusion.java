// Reciprocal rank fusion: merge a keyword ranking and a semantic ranking of the same documents.
// Every list that returned a document gives it 1 / (k + its rank there); the sums decide the final order.
// Only ranks are used, so the two searches' scores need not be on the same scale.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class ReciprocalRankFusion {
    private ReciprocalRankFusion() {}

    private static final String[] SOURCES = {"keyword", "semantic"};
    private static final int[] SCORE = {0, 2}; // the column of each search's own score
    private static final int[] RANK = {1, 3}; // the column of the document's rank in each search
    private static final int FUSED = 4, FINAL = 5;
    private static final double SHOWN = 1000.0; // the table shows fused scores times 1000: a cell has room for three digits

    /** The documents with a positive score, best first. Equal scores keep their original order. */
    public static List<Integer> ranking(double[] scores) {
        List<Integer> order = new ArrayList<>();
        for (int d = 0; d < scores.length; d++) {
            if (scores[d] > 0.0) {
                int place = order.size();
                while (place > 0 && scores[d] > scores[order.get(place - 1)]) {
                    place--;
                }
                order.add(place, d);
            }
        }
        return order;
    }

    /** Each document's fused score: the sum of 1 / (k + rank) over the lists it appears in. */
    public static double[] fuse(TracedGrid table, List<List<Integer>> rankings, double k, int documents) {
        double[] fused = new double[documents];
        for (int source = 0; source < rankings.size(); source++) {
            for (int position = 0; position < rankings.get(source).size(); position++) {
                int d = rankings.get(source).get(position);
                int rank = position + 1;
                table.set(d, RANK[source], rank);
                fused[d] += 1.0 / (k + rank);
                table.setReal(d, FUSED, SHOWN * fused[d]);
            }
        }
        return fused;
    }

    private static String placeName(int rank) {
        return rank == 0 ? "not returned" : "rank " + rank;
    }

    public static void run(Json input, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Json name : input.get("documents").asList()) {
            names.add(name.asString());
        }
        int count = names.size();
        int k = input.get("k").asInt();
        TracedGrid table = t.table("fusion", names,
                List.of("keyword score", "keyword rank", "semantic score", "semantic rank", "fused x 1000", "final rank"));
        t.legend("path", "Winner");
        t.set("k", k);

        // What each search reports. A score of 0 means that search did not return the document.
        double[][] scores = new double[SOURCES.length][count];
        for (int source = 0; source < SOURCES.length; source++) {
            List<Json> reported = input.get(SOURCES[source]).asList();
            for (int d = 0; d < count; d++) {
                scores[source][d] = reported.get(d).asDouble();
            }
        }
        for (int source = 0; source < SOURCES.length; source++) {
            for (int d = 0; d < count; d++) {
                if (scores[source][d] > 0.0) {
                    table.setReal(d, SCORE[source], scores[source][d]);
                } else {
                    table.setText(d, SCORE[source], "-");
                }
            }
        }

        List<List<Integer>> rankings = new ArrayList<>();
        for (int source = 0; source < SOURCES.length; source++) {
            rankings.add(ranking(scores[source]));
        }
        double[] fused = fuse(table, rankings, k, count);
        List<Integer> order = ranking(fused);
        for (int position = 0; position < order.size(); position++) {
            table.set(order.get(position), FINAL, position + 1);
        }
        if (!order.isEmpty()) {
            int winner = order.get(0);
            table.mark(winner, FUSED, "path");
            table.mark(winner, FINAL, "path");
            t.note(names.get(winner) + " wins: keyword " + placeName(table.value(winner, RANK[0])) + ", semantic "
                    + placeName(table.value(winner, RANK[1])));
        }
    }
}
