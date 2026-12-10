// Gated recurrent unit: one GRU cell unrolled over a short sequence, with two gates deciding what to keep and what to replace.
//
// At every step the cell reads the input x and its previous state h, and computes three numbers, each from its
// own weights: the reset gate r and the update gate z (sigmoids, between 0 and 1) and a candidate n (tanh,
// between -1 and 1). The reset gate decides how much of the old state the candidate may see: n is computed
// from x and r * h. The new state is z * h + (1 - z) * n: keep a fraction z of the old state and fill the rest
// with the candidate. There is no separate memory as in an LSTM: the state h is both the memory and the output.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Gru {
    private Gru() {}

    private static final String GATES = "[\"reset\", \"update\", \"candidate\"]";
    private static final String ROWS = "[\"x\", \"reset r\", \"update z\", \"r * h\", \"candidate n\", \"hidden h\"]";

    /** w_x * x + w_h * h + bias, with the weights read from row {@code row}. */
    private static double weightedSum(TracedGrid weights, int row, double x, double h) {
        double wX = weights.getReal(row, 0);
        double wH = weights.getReal(row, 1);
        double bias = weights.getReal(row, 2);
        return wX * x + wH * h + bias;
    }

    /** Step k of the sequence: from the input and the state before, the new state. */
    static double step(TracedGrid weights, TracedGrid table, int k, double x, double h) {
        double r = Fmath.sigmoid(weightedSum(weights, 0, x, h));
        table.setReal(1, k, r);
        double z = Fmath.sigmoid(weightedSum(weights, 1, x, h));
        table.setReal(2, k, z);
        double seen = r * h; // the part of the old state the candidate is allowed to see
        table.setReal(3, k, seen);
        double n = Fmath.tanh(weightedSum(weights, 2, x, seen));
        table.setReal(4, k, n);
        h = z * h + (1.0 - z) * n; // keep a fraction z of the old state, take the rest from the candidate
        table.setReal(5, k, h);
        return h;
    }

    public static void run(Json input, Tracer t) {
        List<String> weightRows = new ArrayList<>();
        for (Json row : input.get("weights").asList()) {
            List<String> cells = new ArrayList<>();
            for (Json w : row.asList()) {
                cells.add(Double.toString(w.asDouble()));
            }
            weightRows.add("[" + String.join(", ", cells) + "]");
        }
        TracedGrid weights = t.grid("weights", Json.parse("{\"values\": [" + String.join(", ", weightRows)
                + "], \"row_labels\": " + GATES + ", \"col_labels\": [\"w_x\", \"w_h\", \"bias\"]}"));
        // One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
        List<Json> xs = input.get("sequence").asList();
        int steps = xs.size();
        List<String> inputs = new ArrayList<>(List.of("null"));
        List<String> empty = new ArrayList<>();
        List<String> columns = new ArrayList<>();
        for (int k = 0; k <= steps; k++) {
            if (k > 0) {
                inputs.add(Double.toString(xs.get(k - 1).asDouble()));
            }
            empty.add("null");
            columns.add("\"" + k + "\"");
        }
        List<String> values = new ArrayList<>(List.of("[" + String.join(", ", inputs) + "]"));
        for (int r = 1; r < 6; r++) {
            values.add("[" + String.join(", ", empty) + "]");
        }
        TracedGrid table = t.grid("steps", Json.parse("{\"values\": [" + String.join(", ", values) + "], \"row_labels\": "
                + ROWS + ", \"col_labels\": [" + String.join(", ", columns) + "]}"));
        TracedPlot chart = t.plot("state", List.of("hidden h", "update z"), "step", "value");
        double h = 0.0;
        table.setReal(5, 0, h);
        chart.add("hidden h", 0, h);
        for (int k = 1; k <= steps; k++) {
            double x = table.getReal(0, k);
            h = step(weights, table, k, x, h);
            chart.add("hidden h", k, h);
            chart.add("update z", k, table.realValue(2, k));
        }
    }
}
