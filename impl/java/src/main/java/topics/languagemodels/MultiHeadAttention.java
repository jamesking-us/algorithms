// Causal multi-head attention: several attention heads read the same sentence side by side, each
// through its own query, key and value projections, so each can look for something different. The
// causal mask hides every later token from every head: a model that writes text must not see ahead.
//
// The projections are set by hand in the input so that each head's pattern is easy to name; a trained
// model learns its own, and they are rarely this tidy.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MultiHeadAttention {
    public static final int ATTENDED = 25; // a weight of this many percent or more is highlighted

    private MultiHeadAttention() {}

    /** One attention head: its name and its three projection matrices. */
    public record Head(String name, double[][] query, double[][] key, double[][] value) {}

    /** A projection matrix times an embedding. */
    public static double[] project(double[][] matrix, double[] vector) {
        double[] out = new double[matrix.length];
        for (int r = 0; r < matrix.length; r++) {
            double total = 0.0;
            for (int c = 0; c < vector.length; c++) {
                total += matrix[r][c] * vector[c];
            }
            out[r] = total;
        }
        return out;
    }

    public static int percent(double weight) {
        return (int) Math.floor(weight * 100.0 + 0.5);
    }

    /** The value to two decimal places, for display. */
    public static double rounded(double value) {
        return Math.floor(value * 100.0 + 0.5) / 100.0;
    }

    /**
     * One head. Row i of the weights table says how much token i takes from each token; the result is
     * the mix of the tokens' value vectors by those weights.
     */
    public static double[][] attend(double[][] x, Head head, boolean causal, TracedGrid weights) {
        int n = x.length;
        double[][] keys = new double[n][];
        double[][] values = new double[n][];
        for (int i = 0; i < n; i++) {
            keys[i] = project(head.key(), x[i]);
            values[i] = project(head.value(), x[i]);
        }
        double[][] mixed = new double[n][];
        for (int i = 0; i < n; i++) {
            double[] query = project(head.query(), x[i]);
            int seen = causal ? i + 1 : n; // the causal mask: token i sees tokens 0..i only

            // Scores are dot products of the query with each visible key; a softmax turns them into weights.
            double[] scores = new double[seen];
            for (int j = 0; j < seen; j++) {
                double dot = 0.0;
                for (int c = 0; c < query.length; c++) {
                    dot += query[c] * keys[j][c];
                }
                scores[j] = dot;
            }
            double largest = scores[0];
            for (double score : scores) {
                largest = Math.max(largest, score);
            }
            double[] raised = new double[seen];
            for (int j = 0; j < seen; j++) {
                raised[j] = Fmath.exp(scores[j] - largest);
            }
            double total = 0.0;
            for (double value : raised) {
                total += value;
            }

            double[] out = new double[values[0].length];
            for (int j = 0; j < seen; j++) {
                double weight = raised[j] / total;
                weights.set(i, j, percent(weight));
                if (percent(weight) >= ATTENDED) {
                    weights.mark(i, j, j > i ? "frontier" : "done");
                }
                for (int c = 0; c < out.length; c++) {
                    out[c] += weight * values[j][c];
                }
            }
            for (int j = seen; j < n; j++) {
                weights.mark(i, j, "rejected");
            }
            mixed[i] = out;
        }
        return mixed;
    }

    private static double[][] matrix(Json rows) {
        double[][] m = new double[rows.size()][];
        for (int r = 0; r < m.length; r++) {
            Json row = rows.get(r);
            m[r] = new double[row.size()];
            for (int c = 0; c < m[r].length; c++) {
                m[r][c] = row.get(c).asDouble();
            }
        }
        return m;
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Weight of " + ATTENDED + "% or more");
        t.legend("rejected", "Masked: a later token");
        t.legend("frontier", "Looks at a later token");
        List<String> tokens = new ArrayList<>();
        for (Json token : input.get("tokens").asList()) {
            tokens.add(token.asString());
        }
        int n = tokens.size();
        double[][] x = matrix(input.get("embeddings")); // one vector per token: its position and what kind of word it is
        List<Head> heads = new ArrayList<>();
        for (Json head : input.get("heads").asList()) {
            heads.add(new Head(head.get("name").asString(), matrix(head.get("query")), matrix(head.get("key")),
                    matrix(head.get("value"))));
        }
        boolean causal = input.get("causal").asBoolean();
        t.set("causal mask", causal);
        List<TracedGrid> tables = new ArrayList<>();
        for (Head head : heads) {
            tables.add(t.table(head.name(), tokens, tokens));
        }
        List<String> columns = new ArrayList<>();
        for (int h = 0; h < heads.size(); h++) {
            for (int c = 0; c < heads.get(h).value().length; c++) {
                columns.add((h + 1) + "." + (c + 1));
            }
        }
        TracedGrid output = t.table("output", tokens, columns);

        // Every head works alone on the same embeddings; the layer's output puts their results side by side.
        int first = 0;
        for (int h = 0; h < heads.size(); h++) {
            t.set("head", heads.get(h).name());
            double[][] mixed = attend(x, heads.get(h), causal, tables.get(h));
            for (int i = 0; i < n; i++) {
                for (int c = 0; c < mixed[i].length; c++) {
                    output.setReal(i, first + c, rounded(mixed[i][c]));
                }
            }
            first += heads.get(h).value().length;
        }
    }
}
