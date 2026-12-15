// Low-rank adaptation (LoRA): leave a trained weight matrix W frozen and learn a small correction B·A beside it.
//
// The adapted layer computes (W + B·A)·x. Only the thin matrices B (outputs x rank) and A (rank x inputs)
// are trained, by gradient descent on a small regression task whose targets come from W plus a wanted
// change; W itself is never written.
package topics.languagemodels;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LowRankAdaptation {
    private LowRankAdaptation() {}

    /** The matrix applied to a vector. */
    public static double[] times(double[][] matrix, double[] x) {
        double[] result = new double[matrix.length];
        for (int i = 0; i < matrix.length; i++) {
            double total = 0.0;
            for (int j = 0; j < x.length; j++) {
                total += matrix[i][j] * x[j];
            }
            result[i] = total;
        }
        return result;
    }

    /** The update B·A as a full matrix: every row of B against every column of A. */
    public static double[][] product(double[][] b, double[][] a) {
        double[][] result = new double[b.length][a[0].length];
        for (int i = 0; i < b.length; i++) {
            for (int j = 0; j < a[0].length; j++) {
                double total = 0.0;
                for (int k = 0; k < a.length; k++) {
                    total += b[i][k] * a[k][j];
                }
                result[i][j] = total;
            }
        }
        return result;
    }

    /** The frozen matrix W and the trainable pair B, A. B starts at zero, so the update B·A starts at zero too. */
    public static final class Adapter {
        /** A layer's output, and A·x, which the slopes need. */
        public record Pass(double[] out, double[] squeezed) {}

        private final double[][] frozen;
        final double[][] a;
        final double[][] b;

        public Adapter(double[][] frozen, int rank, Prng prng) {
            this.frozen = frozen;
            int outputs = frozen.length;
            int inputs = frozen[0].length;
            a = new double[rank][inputs];
            for (int k = 0; k < rank; k++) {
                for (int j = 0; j < inputs; j++) {
                    a[k][j] = (prng.nextDouble() - 0.5) * 0.6;
                }
            }
            b = new double[outputs][rank];
        }

        /** The layer's output W·x + B·(A·x), and A·x. */
        public Pass forward(double[] x) {
            double[] squeezed = times(a, x);
            double[] base = times(frozen, x);
            double[] extra = times(b, squeezed);
            double[] out = new double[base.length];
            for (int i = 0; i < base.length; i++) {
                out[i] = base[i] + extra[i];
            }
            return new Pass(out, squeezed);
        }

        /** Half the squared error, averaged over the examples. */
        public double loss(List<double[]> xs, List<double[]> ys) {
            double total = 0.0;
            for (int n = 0; n < xs.size(); n++) {
                double[] out = forward(xs.get(n)).out();
                for (int i = 0; i < out.length; i++) {
                    total += (out[i] - ys.get(n)[i]) * (out[i] - ys.get(n)[i]);
                }
            }
            return total / (2 * xs.size());
        }

        /** One step of gradient descent on A and B. No slope is computed for W: it is frozen. */
        public void step(List<double[]> xs, List<double[]> ys, double rate) {
            int rank = a.length;
            double[][] slopeA = new double[rank][a[0].length];
            double[][] slopeB = new double[b.length][rank];
            for (int n = 0; n < xs.size(); n++) {
                Pass pass = forward(xs.get(n));
                double[] squeezed = pass.squeezed();
                double[] error = new double[pass.out().length];
                for (int i = 0; i < error.length; i++) {
                    error[i] = pass.out()[i] - ys.get(n)[i];
                }
                for (int i = 0; i < error.length; i++) {
                    for (int k = 0; k < rank; k++) {
                        slopeB[i][k] += error[i] * squeezed[k];
                    }
                }
                for (int k = 0; k < rank; k++) {
                    double back = 0.0; // the error as seen through column k of B
                    for (int i = 0; i < error.length; i++) {
                        back += b[i][k] * error[i];
                    }
                    for (int j = 0; j < xs.get(n).length; j++) {
                        slopeA[k][j] += back * xs.get(n)[j];
                    }
                }
            }
            for (int k = 0; k < rank; k++) {
                for (int j = 0; j < a[k].length; j++) {
                    a[k][j] -= rate * slopeA[k][j] / xs.size();
                }
            }
            for (int i = 0; i < b.length; i++) {
                for (int k = 0; k < rank; k++) {
                    b[i][k] -= rate * slopeB[i][k] / xs.size();
                }
            }
        }
    }

    /** The labels 1, 2, ... for the rows or columns of a table. */
    private static List<String> numbered(int count) {
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            labels.add(String.valueOf(k + 1));
        }
        return labels;
    }

    private static void show(TracedGrid table, double[][] values) {
        for (int r = 0; r < values.length; r++) {
            for (int c = 0; c < values[r].length; c++) {
                table.setReal(r, c, values[r][c]);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        TracedGrid frozenTable = t.grid("W (frozen)", input.get("frozen"));
        TracedGrid wantedTable = t.grid("wanted change", input.get("wanted"));
        int outputs = frozenTable.rows();
        int inputs = frozenTable.cols();
        double[][] frozen = new double[outputs][inputs];
        double[][] wanted = new double[outputs][inputs];
        double[][] goal = new double[outputs][inputs]; // the matrix the fine-tuning should reach: W + the wanted change
        for (int r = 0; r < outputs; r++) {
            for (int c = 0; c < inputs; c++) {
                frozen[r][c] = frozenTable.realValue(r, c);
                wanted[r][c] = wantedTable.realValue(r, c);
                goal[r][c] = frozen[r][c] + wanted[r][c];
            }
        }
        int rank = input.get("rank").asInt();
        Prng prng = new Prng(input.get("seed").asLong());
        Adapter model = new Adapter(frozen, rank, prng);

        // The task: examples whose targets come from the goal.
        List<double[]> xs = new ArrayList<>();
        List<double[]> ys = new ArrayList<>();
        int examples = input.get("examples").asInt();
        for (int n = 0; n < examples; n++) {
            double[] x = new double[inputs];
            for (int j = 0; j < inputs; j++) {
                x[j] = prng.nextDouble() * 2.0 - 1.0;
            }
            xs.add(x);
            ys.add(times(goal, x));
        }

        TracedGrid updateTable = t.table("B·A", numbered(outputs), numbered(inputs));
        TracedGrid bTable = t.table("B", numbered(outputs), numbered(rank));
        TracedGrid aTable = t.table("A", numbered(rank), numbered(inputs));
        TracedPlot chart = t.plot("loss", List.of("loss"), "epoch", "half mean squared error");
        t.set("numbers in W", outputs * inputs);
        t.set("numbers trained", rank * (outputs + inputs));
        show(bTable, model.b);
        show(aTable, model.a);
        show(updateTable, product(model.b, model.a));

        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        int plotEvery = input.get("plot_every").asInt();
        double rate = input.get("learning_rate").asDouble();
        for (int epoch = 1; epoch <= epochs; epoch++) {
            if ((epoch - 1) % plotEvery == 0) {
                chart.add("loss", epoch - 1, model.loss(xs, ys));
            }
            model.step(xs, ys, rate);
            if (epoch % every == 0 || epoch == epochs) {
                t.set("epoch", epoch);
                show(bTable, model.b);
                show(aTable, model.a);
                show(updateTable, product(model.b, model.a));
            }
        }
        double finalLoss = model.loss(xs, ys);
        chart.add("loss", epochs, finalLoss);
        t.set("loss", finalLoss);
        double gap = 0.0; // the largest difference between the learned update and the wanted change
        double[][] learned = product(model.b, model.a);
        for (int r = 0; r < outputs; r++) {
            for (int c = 0; c < inputs; c++) {
                gap = Math.max(gap, Math.abs(learned[r][c] - wanted[r][c]));
            }
        }
        t.set("largest gap", gap);
        if (gap < 0.05) {
            t.note("B·A matches the wanted change with " + (rank * (outputs + inputs)) + " trained numbers; W's "
                    + (outputs * inputs) + " were never written");
        } else {
            t.note("Rank " + rank + " cannot reach the wanted change: the loss has stopped falling above zero");
        }
    }
}
