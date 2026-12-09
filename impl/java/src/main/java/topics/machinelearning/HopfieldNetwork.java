// Hopfield network: store a few binary pictures in the weights between every pair of units, then recall one from a damaged copy.
//
// Each unit is +1 or -1. Hebbian storage sets the weight between units i and j to the sum, over the stored
// patterns, of x_i * x_j: units that agree in the patterns excite each other, units that disagree inhibit
// each other. (Textbooks often divide by the number of units; that changes no sign, so no decision.)
// Recall updates one unit at a time, in a random order: the unit takes the sign of its input, the weighted
// sum of all the others. Each such update can only lower the energy E = -1/2 * sum of w_ij * s_i * s_j, so
// the state slides downhill until no unit wants to change.
package topics.machinelearning;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class HopfieldNetwork {
    private HopfieldNetwork() {}

    private static String stateOf(int unit) {
        return unit == 1 ? "frontier" : "visited"; // on, off
    }

    /** Hebbian learning: w_ij is the sum over the patterns of x_i * x_j, and no unit connects to itself. */
    static int[][] store(List<int[]> patterns) {
        int units = patterns.get(0).length;
        int[][] weights = new int[units][units];
        for (int i = 0; i < units; i++) {
            for (int j = 0; j < units; j++) {
                if (i != j) {
                    int total = 0;
                    for (int[] pattern : patterns) {
                        total += pattern[i] * pattern[j];
                    }
                    weights[i][j] = total;
                }
            }
        }
        return weights;
    }

    /** The input to unit i: the weighted sum of every other unit's state. */
    static int field(int[][] weights, int[] state, int i) {
        int total = 0;
        for (int j = 0; j < state.length; j++) {
            total += weights[i][j] * state[j];
        }
        return total;
    }

    /** E = -1/2 * sum over i and j of w_ij * s_i * s_j. Stored patterns sit at the bottom of valleys. */
    static int energy(int[][] weights, int[] state) {
        int total = 0;
        for (int i = 0; i < state.length; i++) {
            total += state[i] * field(weights, state, i);
        }
        return -total / 2; // the sum counts every pair twice, so it is even
    }

    /** Update units one at a time until a whole sweep changes nothing. Returns the number of sweeps made. */
    static int recall(int[][] weights, int[] state, TracedGrid picture, TracedPlot chart, Tracer t, int maxSweeps, Prng prng) {
        int units = state.length;
        int cols = picture.cols();
        int updates = 0;
        for (int sweep = 1; sweep <= maxSweeps; sweep++) {
            t.set("sweep", sweep);
            List<Integer> order = new ArrayList<>();
            for (int i = 0; i < units; i++) {
                order.add(i);
            }
            prng.shuffle(order); // asynchronous: a fresh random order every sweep
            int flips = 0;
            for (int i : order) {
                picture.get(i / cols, i % cols);
                int h = field(weights, state, i);
                int wanted = state[i];
                if (h > 0) {
                    wanted = 1;
                } else if (h < 0) {
                    wanted = -1; // an input of exactly 0 leaves the unit as it is
                }
                updates++;
                if (wanted != state[i]) {
                    state[i] = wanted;
                    picture.mark(i / cols, i % cols, stateOf(wanted));
                    flips++;
                    chart.add("energy", updates, energy(weights, state));
                }
            }
            t.set("flips", flips);
            if (flips == 0) {
                t.note("A whole sweep changed nothing: the state is a minimum of the energy");
                return sweep;
            }
        }
        return maxSweeps;
    }

    /** A picture of '#' (on, +1) and '.' (off, -1), read row by row. */
    private static int[] toUnits(Json rows) {
        StringBuilder all = new StringBuilder();
        for (Json row : rows.asList()) {
            all.append(row.asString());
        }
        int[] units = new int[all.length()];
        for (int i = 0; i < units.length; i++) {
            units[i] = all.charAt(i) == '#' ? 1 : -1;
        }
        return units;
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "On (+1)");
        t.legend("visited", "Off (-1)");
        List<int[]> patterns = new ArrayList<>();
        for (Json rows : input.get("patterns").asList()) {
            patterns.add(toUnits(rows));
        }
        Json start = input.get("start");
        int rows = start.size();
        int cols = start.get(0).asString().length();
        List<String> lines = new ArrayList<>();
        for (int r = 0; r < rows; r++) {
            lines.add("\"" + ".".repeat(cols) + "\"");
        }
        Json blank = Json.parse("{\"cells\": [" + String.join(", ", lines) + "]}");
        for (int p = 0; p < patterns.size(); p++) {
            TracedGrid shown = t.grid("pattern " + (p + 1), blank);
            for (int i = 0; i < rows * cols; i++) {
                if (patterns.get(p)[i] == 1) {
                    shown.mark(i / cols, i % cols, stateOf(1));
                }
            }
        }
        int[][] weights = store(patterns);
        t.note("Stored " + patterns.size() + " patterns: each weight is the sum of x_i * x_j over them");

        int[] state = toUnits(start);
        TracedGrid picture = t.grid("state", blank);
        for (int i = 0; i < rows * cols; i++) {
            picture.mark(i / cols, i % cols, stateOf(state[i]));
        }
        TracedPlot chart = t.plot("energy", List.of("energy"), "update", "energy");
        chart.add("energy", 0, energy(weights, state));
        recall(weights, state, picture, chart, t, input.get("max_sweeps").asInt(), new Prng(input.get("seed").asLong()));

        // Which stored pattern, if any, came back? A pattern's negative is a minimum too.
        for (int p = 0; p < patterns.size(); p++) {
            int overlap = 0;
            for (int i = 0; i < state.length; i++) {
                overlap += state[i] * patterns.get(p)[i];
            }
            t.set("overlap " + (p + 1), overlap);
            if (overlap == state.length) {
                t.note("Recalled pattern " + (p + 1) + " exactly");
            } else if (overlap == -state.length) {
                t.note("Recalled the negative of pattern " + (p + 1) + ": flipping every unit leaves the energy unchanged");
            }
        }
    }
}
