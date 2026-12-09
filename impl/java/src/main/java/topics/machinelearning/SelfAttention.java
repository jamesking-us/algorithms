// Self-attention: every token scores every other token, turns the scores into weights with a softmax, and takes the weighted mix of their values.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SelfAttention {
    private static final double SCALE = 0.5; // 1 / √d for vectors of d = 4 numbers, so that scores do not grow with the length of the vectors

    private SelfAttention() {}

    private static void markRow(TracedGrid table, int row, String state) {
        for (int c = 0; c < table.cols(); c++) {
            table.mark(row, c, state);
        }
    }

    /**
     * Fill {@code output} row by row: row i is the mix of the value rows, weighted by how well query i matches each key.
     *
     * <p>With {@code causal} a token may only look at itself and the tokens before it, as in a model that writes text.
     */
    public static void attention(TracedGrid queries, TracedGrid keys, TracedGrid values,
            TracedGrid scores, TracedGrid weights, TracedGrid output, Tracer t, boolean causal) {
        int n = queries.rows();
        int d = queries.cols();
        for (int i = 0; i < n; i++) {
            markRow(queries, i, "active");
            int seen = causal ? i + 1 : n;

            // Scores: the dot product of query i with every key, scaled by 1/√d.
            for (int j = 0; j < n; j++) {
                if (j >= seen) {
                    scores.mark(i, j, "rejected"); // a later token: masked out
                    weights.mark(i, j, "rejected");
                    continue;
                }
                double dot = 0.0;
                for (int c = 0; c < d; c++) {
                    dot += queries.realValue(i, c) * keys.realValue(j, c);
                }
                scores.setReal(i, j, dot * SCALE);
            }

            // Softmax along the row. Subtracting the largest score first keeps exp from overflowing
            // and changes nothing else: the common factor cancels when the row is divided by its sum.
            double largest = scores.realValue(i, 0);
            for (int j = 1; j < seen; j++) {
                largest = Math.max(largest, scores.realValue(i, j));
            }
            t.set("largest score", largest);
            double total = 0.0;
            for (int j = 0; j < seen; j++) {
                double raised = Fmath.exp(scores.getReal(i, j) - largest);
                weights.setReal(i, j, raised);
                total += raised;
            }
            t.set("row sum", total);
            for (int j = 0; j < seen; j++) {
                weights.setReal(i, j, weights.realValue(i, j) / total);
            }

            // The output for token i: each value row times its weight, added up.
            for (int c = 0; c < d; c++) {
                double mixed = 0.0;
                for (int j = 0; j < seen; j++) {
                    mixed += weights.realValue(i, j) * values.realValue(j, c);
                }
                output.setReal(i, c, mixed);
            }
            markRow(queries, i, "idle");
        }
        t.set("largest score", null);
        t.set("row sum", null);
    }

    private static List<String> labels(Json list) {
        List<String> out = new ArrayList<>();
        for (Json label : list.asList()) {
            out.add(label.asString());
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        TracedGrid queries = t.grid("queries", input.get("queries"));
        TracedGrid keys = t.grid("keys", input.get("keys"));
        TracedGrid values = t.grid("values", input.get("values"));
        List<String> tokens = labels(input.get("queries").get("row_labels"));
        TracedGrid scores = t.table("scores", tokens, tokens);
        TracedGrid weights = t.table("weights", tokens, tokens);
        TracedGrid output = t.table("output", tokens, labels(input.get("values").get("col_labels")));
        boolean causal = input.get("causal").asBoolean();
        t.set("causal", causal);
        attention(queries, keys, values, scores, weights, output, t, causal);
    }
}
