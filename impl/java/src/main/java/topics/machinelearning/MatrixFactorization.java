// Matrix factorization: learn a few numbers per user and per item whose products reproduce the known ratings, then use them to fill the gaps.
//
// Each user u gets a vector p_u and each item i a vector q_i, both of length k. The predicted rating is the dot
// product p_u . q_i. Stochastic gradient descent visits the known ratings one at a time, in a random order
// each epoch, and nudges both vectors to shrink the error e = r - p_u . q_i, with a small penalty on their size
// so that they do not grow to fit noise:
//
//     p_u += rate * (e * q_i - penalty * p_u)        q_i += rate * (e * p_u - penalty * q_i)
//
// The gaps are never trained on. Their predictions come for free, from vectors shaped by the other ratings.
package topics.machinelearning;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class MatrixFactorization {
    private MatrixFactorization() {}

    private record Rating(int user, int item, double value) {}

    private record Cell(int user, int item) {}

    /** p_u . q_i, untraced. */
    public static double predict(TracedGrid users, TracedGrid items, int u, int i) {
        double total = 0.0;
        for (int f = 0; f < users.cols(); f++) {
            total += users.realValue(u, f) * items.realValue(i, f);
        }
        return total;
    }

    /** One update from one known rating; returns the error before it. */
    public static double sgdStep(TracedGrid users, TracedGrid items, int u, int i, double rating, double rate, double penalty) {
        double error = rating - predict(users, items, u, i);
        for (int f = 0; f < users.cols(); f++) {
            double p = users.realValue(u, f);
            double q = items.realValue(i, f);
            users.setReal(u, f, p + rate * (error * q - penalty * p));
            items.setReal(i, f, q + rate * (error * p - penalty * q));
        }
        return error;
    }

    private static double meanSquaredError(TracedGrid users, TracedGrid items, List<Rating> known) {
        double total = 0.0;
        for (Rating r : known) {
            double e = r.value() - predict(users, items, r.user(), r.item());
            total += e * e;
        }
        return total / known.size();
    }

    /** Write the prediction into every cell that had no rating. */
    private static void fillGaps(TracedGrid ratings, TracedGrid users, TracedGrid items, List<Cell> gaps) {
        for (Cell g : gaps) {
            ratings.setReal(g.user(), g.item(), predict(users, items, g.user(), g.item()));
        }
    }

    /**
     * Train on the known ratings for a number of epochs. The first epoch is shown in full; after that the error
     * is plotted every epoch, and the tables are brought up to date every {@code every} epochs and at the end.
     */
    public static double factorize(TracedGrid ratings, TracedGrid users, TracedGrid items, TracedPlot chart, Tracer t,
            Prng prng, int epochs, int every, double rate, double penalty) {
        List<Rating> known = new ArrayList<>();
        List<Cell> gaps = new ArrayList<>();
        for (int u = 0; u < ratings.rows(); u++) {
            for (int i = 0; i < ratings.cols(); i++) {
                if (ratings.value(u, i) != 0) {
                    known.add(new Rating(u, i, ratings.realValue(u, i)));
                } else {
                    gaps.add(new Cell(u, i));
                }
            }
        }
        for (Cell g : gaps) {
            ratings.mark(g.user(), g.item(), "frontier");
        }
        chart.add("mean squared error", 0, meanSquaredError(users, items, known));
        List<Integer> order = new ArrayList<>();
        for (int k = 0; k < known.size(); k++) {
            order.add(k);
        }
        for (int epoch = 1; epoch <= epochs; epoch++) {
            if (epoch > 1) {
                t.pause();
            }
            prng.shuffle(order);
            for (int k : order) {
                Rating r = known.get(k);
                double rating = ratings.getReal(r.user(), r.item());
                sgdStep(users, items, r.user(), r.item(), rating, rate, penalty);
            }
            t.resume();
            double error = meanSquaredError(users, items, known);
            chart.add("mean squared error", epoch, error);
            if (epoch > 1 && epoch % every != 0 && epoch != epochs) {
                continue;
            }
            if (epoch > 1) {
                for (int u = 0; u < users.rows(); u++) { // the tables were not shown changing while recording was paused
                    for (int f = 0; f < users.cols(); f++) {
                        users.setReal(u, f, users.realValue(u, f));
                    }
                }
                for (int i = 0; i < items.rows(); i++) {
                    for (int f = 0; f < items.cols(); f++) {
                        items.setReal(i, f, items.realValue(i, f));
                    }
                }
            }
            t.set("epoch", epoch);
            t.set("mean squared error", error);
            fillGaps(ratings, users, items, gaps);
            if (epoch == 1 && epochs > 1) {
                t.note("Skipping ahead: the tables are shown again every " + every + " epochs");
            }
        }
        return meanSquaredError(users, items, known);
    }

    private static String quoted(Json names) {
        List<String> out = new ArrayList<>();
        for (Json name : names.asList()) {
            out.add("\"" + name.asString() + "\"");
        }
        return "[" + String.join(", ", out) + "]";
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "Predicted");
        Json names = input.get("users");
        Json titles = input.get("items");
        int k = input.get("factors").asInt();
        List<String> ratingRows = new ArrayList<>();
        for (Json row : input.get("ratings").asList()) {
            List<String> cells = new ArrayList<>();
            for (Json r : row.asList()) {
                cells.add(r.isNull() ? "null" : Integer.toString(r.asInt()));
            }
            ratingRows.add("[" + String.join(", ", cells) + "]");
        }
        TracedGrid ratings = t.grid("ratings", Json.parse("{\"values\": [" + String.join(", ", ratingRows)
                + "], \"row_labels\": " + quoted(names) + ", \"col_labels\": " + quoted(titles) + "}"));
        List<String> factorLabels = new ArrayList<>();
        for (int f = 1; f <= k; f++) {
            factorLabels.add("\"f" + f + "\"");
        }
        String factors = "[" + String.join(", ", factorLabels) + "]";
        Prng prng = new Prng(input.get("seed").asLong());
        // Small random starting vectors, users first, then items.
        List<String> start = new ArrayList<>();
        for (int r = 0; r < names.size() + titles.size(); r++) {
            List<String> row = new ArrayList<>();
            for (int f = 0; f < k; f++) {
                row.add(Double.toString(0.1 + 0.4 * prng.nextDouble()));
            }
            start.add("[" + String.join(", ", row) + "]");
        }
        TracedGrid users = t.grid("users", Json.parse("{\"values\": [" + String.join(", ", start.subList(0, names.size()))
                + "], \"row_labels\": " + quoted(names) + ", \"col_labels\": " + factors + "}"));
        TracedGrid items = t.grid("items", Json.parse("{\"values\": [" + String.join(", ", start.subList(names.size(), start.size()))
                + "], \"row_labels\": " + quoted(titles) + ", \"col_labels\": " + factors + "}"));
        TracedPlot chart = t.plot("training", List.of("mean squared error"), "epoch", "mean squared error");
        factorize(ratings, users, items, chart, t, prng, input.get("epochs").asInt(), input.get("every").asInt(),
                input.get("rate").asDouble(), input.get("penalty").asDouble());
    }
}
