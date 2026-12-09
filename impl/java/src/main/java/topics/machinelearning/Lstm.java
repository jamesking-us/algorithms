// LSTM: one long short-term memory cell unrolled over a short sequence, with its gates deciding what to forget, write and show.
//
// At every step the cell reads the input x and its own previous output h, and computes four numbers, each
// from its own weights: the forget gate f, the input gate i and the output gate o (sigmoids, between 0 and 1)
// and a candidate value g (tanh, between -1 and 1). The memory c is then f * c + i * g: keep a fraction f of
// what was there and write a fraction i of the candidate. The output is h = o * tanh(c). Because c is carried
// forward by multiplication with f alone, it can hold a value unchanged for as long as f stays near 1.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Lstm {
    private Lstm() {}

    private static final String GATES = "[\"forget\", \"input\", \"candidate\", \"output\"]";
    private static final String ROWS = "[\"x\", \"forget f\", \"input i\", \"candidate g\", \"output o\", \"cell c\", \"hidden h\"]";

    /** The weighted sum for one gate: w_x * x + w_h * h + bias, with the weights read from row {@code row}. */
    private static double gate(TracedGrid weights, int row, double x, double h) {
        double wX = weights.getReal(row, 0);
        double wH = weights.getReal(row, 1);
        double bias = weights.getReal(row, 2);
        return wX * x + wH * h + bias;
    }

    /** Step k of the sequence: from the input and the state before, the new cell state and output, as {c, h}. */
    static double[] step(TracedGrid weights, TracedGrid table, int k, double x, double c, double h) {
        double f = Fmath.sigmoid(gate(weights, 0, x, h));
        table.setReal(1, k, f);
        double i = Fmath.sigmoid(gate(weights, 1, x, h));
        table.setReal(2, k, i);
        double g = Fmath.tanh(gate(weights, 2, x, h));
        table.setReal(3, k, g);
        double o = Fmath.sigmoid(gate(weights, 3, x, h));
        table.setReal(4, k, o);
        c = f * c + i * g; // keep part of the old memory, write part of the candidate
        table.setReal(5, k, c);
        h = o * Fmath.tanh(c); // show part of the memory
        table.setReal(6, k, h);
        return new double[] {c, h};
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
        for (int r = 1; r < 7; r++) {
            values.add("[" + String.join(", ", empty) + "]");
        }
        TracedGrid table = t.grid("steps", Json.parse("{\"values\": [" + String.join(", ", values) + "], \"row_labels\": "
                + ROWS + ", \"col_labels\": [" + String.join(", ", columns) + "]}"));
        TracedPlot chart = t.plot("state", List.of("cell c", "hidden h"), "step", "value");
        double c = 0.0;
        double h = 0.0;
        table.setReal(5, 0, c);
        table.setReal(6, 0, h);
        chart.add("cell c", 0, c);
        chart.add("hidden h", 0, h);
        for (int k = 1; k <= steps; k++) {
            double x = table.getReal(0, k);
            double[] state = step(weights, table, k, x, c, h);
            c = state[0];
            h = state[1];
            chart.add("cell c", k, c);
            chart.add("hidden h", k, h);
        }
    }
}
