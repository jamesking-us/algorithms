// Sparse autoencoder: find the features hidden in a layer's activations by learning a wider, sparser code for them.
//
// The activations here are made the way `machine-learning/superposition` stores them: five features, rarely on
// together, each written along its own fixed direction of a plane. The autoencoder sees only the 2-d points. It
// has more hidden units than the plane has dimensions, f = ReLU(E·x + b), and rebuilds x' = D·f. Training
// minimises the squared error plus `penalty` times the sum of the units' outputs (an L1 penalty), with every
// column of D kept one unit long. With the right penalty the columns of D turn to the hidden directions.
package topics.machinelearning;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class SparseAutoencoder {
    private SparseAutoencoder() {}

    /** A unit's dot is drawn this far along its direction, inside the ring of feature labels. */
    private static final double RADIUS = 0.6;

    /** A unit within about 8 degrees of a feature's direction (cosine 0.99) has found it. */
    static final double MATCH = 0.99;

    /** Newton's method for the square root: the same steps in every language. */
    static double squareRoot(double x) {
        if (x <= 0.0) {
            return 0.0;
        }
        double guess = x > 1.0 ? x : 1.0;
        for (int k = 0; k < 80; k++) {
            double better = 0.5 * (guess + x / guess);
            if (better >= guess) {
                break;
            }
            guess = better;
        }
        return guess;
    }

    /** A unit vector for each angle, given in degrees. */
    static double[][] featureDirections(Json angles) {
        double[][] directions = new double[angles.size()][];
        for (int i = 0; i < directions.length; i++) {
            double turn = angles.get(i).asDouble() * Fmath.PI / 180.0;
            directions[i] = new double[] {Fmath.cos(turn), Fmath.sin(turn)};
        }
        return directions;
    }

    /** Each feature is off with probability `sparsity`, otherwise uniform in [0, 1); the point is their weighted sum. */
    static double[][] makeActivations(Prng prng, int count, double[][] directions, double sparsity) {
        double[][] points = new double[count][];
        for (int n = 0; n < count; n++) {
            double x = 0.0;
            double y = 0.0;
            for (double[] direction : directions) {
                double value = prng.nextDouble();
                double keep = prng.nextDouble();
                if (keep >= sparsity) {
                    x += value * direction[0];
                    y += value * direction[1];
                }
            }
            points[n] = new double[] {x, y};
        }
        return points;
    }

    /** `units` hidden ReLU units between two numbers in and two numbers out. */
    static final class Autoencoder {
        /** One direction per unit, kept one unit long. */
        final double[][] decoder;
        final double[][] encoder;
        final double[] bias;

        Autoencoder(int units, Prng prng) {
            decoder = new double[units][];
            encoder = new double[units][];
            for (int j = 0; j < units; j++) {
                double x = prng.nextGaussian();
                double y = prng.nextGaussian();
                double length = squareRoot(x * x + y * y);
                decoder[j] = length > 0.0 ? new double[] {x / length, y / length} : new double[] {1.0, 0.0};
                // Each unit starts by reading along the direction it writes.
                encoder[j] = decoder[j].clone();
            }
            bias = new double[units];
        }

        /** f = ReLU(E·x + b): how strongly each unit fires on this point. */
        double[] encode(double[] point) {
            double[] code = new double[bias.length];
            for (int j = 0; j < bias.length; j++) {
                double total = bias[j] + encoder[j][0] * point[0] + encoder[j][1] * point[1];
                code[j] = total > 0.0 ? total : 0.0;
            }
            return code;
        }

        /** x' = D·f: every firing unit adds its direction, scaled by how strongly it fires. */
        double[] decode(double[] code) {
            double x = 0.0;
            double y = 0.0;
            for (int j = 0; j < code.length; j++) {
                x += code[j] * decoder[j][0];
                y += code[j] * decoder[j][1];
            }
            return new double[] {x, y};
        }

        /** One step of gradient descent on squared error + penalty · (sum of the code), over all the points. */
        void step(double[][] points, double penalty, double rate) {
            int units = bias.length;
            double[][] encoderSlope = new double[units][2];
            double[][] decoderSlope = new double[units][2];
            double[] biasSlope = new double[units];
            for (double[] point : points) {
                double[] code = encode(point);
                double[] rebuilt = decode(code);
                double errorX = 2.0 * (rebuilt[0] - point[0]);
                double errorY = 2.0 * (rebuilt[1] - point[1]);
                for (int j = 0; j < units; j++) {
                    if (code[j] > 0.0) {
                        decoderSlope[j][0] += errorX * code[j];
                        decoderSlope[j][1] += errorY * code[j];
                        // The penalty pulls every firing unit down by the same amount, however strongly it fires.
                        double back = errorX * decoder[j][0] + errorY * decoder[j][1] + penalty;
                        encoderSlope[j][0] += back * point[0];
                        encoderSlope[j][1] += back * point[1];
                        biasSlope[j] += back;
                    }
                }
            }
            int count = points.length;
            for (int j = 0; j < units; j++) {
                encoder[j][0] -= rate * encoderSlope[j][0] / count;
                encoder[j][1] -= rate * encoderSlope[j][1] / count;
                bias[j] -= rate * biasSlope[j] / count;
                double x = decoder[j][0] - rate * decoderSlope[j][0] / count;
                double y = decoder[j][1] - rate * decoderSlope[j][1] / count;
                // Without this a unit could dodge the penalty by firing weakly and writing with a long direction.
                double length = squareRoot(x * x + y * y);
                if (length > 0.0) {
                    decoder[j] = new double[] {x / length, y / length};
                }
            }
        }
    }

    /** What the autoencoder does on the points: how well it rebuilds them and how many units it uses. */
    static final class Measures {
        /** The number of points each unit fires on. */
        final int[] fired;
        /** Mean squared distance between a point and its rebuilt copy. */
        final double error;
        /** Mean number of units firing on a point. */
        final double active;

        Measures(Autoencoder model, double[][] points) {
            int units = model.bias.length;
            fired = new int[units];
            double total = 0.0;
            int firing = 0;
            for (double[] point : points) {
                double[] code = model.encode(point);
                double[] rebuilt = model.decode(code);
                total += (rebuilt[0] - point[0]) * (rebuilt[0] - point[0])
                        + (rebuilt[1] - point[1]) * (rebuilt[1] - point[1]);
                for (int j = 0; j < units; j++) {
                    if (code[j] > 0.0) {
                        fired[j]++;
                        firing++;
                    }
                }
            }
            error = total / points.length;
            active = (double) firing / points.length;
        }
    }

    /** The cosine of the angle between two unit vectors. */
    static double cosine(double[] a, double[] b) {
        return a[0] * b[0] + a[1] * b[1];
    }

    /** The feature whose direction is closest to this unit's (the largest cosine; the first one on a tie). */
    static int nearestFeature(double[] direction, double[][] features) {
        int best = 0;
        for (int i = 1; i < features.length; i++) {
            if (cosine(direction, features[i]) > cosine(direction, features[best])) {
                best = i;
            }
        }
        return best;
    }

    /** A share as a whole percentage, rounded half away from zero. */
    static int percent(double share) {
        double scaled = share * 100.0;
        return scaled >= 0.0 ? (int) (scaled + 0.5) : -(int) (-scaled + 0.5);
    }

    /** Most of the movement is early: show every `every` epochs for the first ten times, then a tenth as often. */
    static boolean isShown(int epoch, int every, int epochs) {
        if (epoch == epochs) {
            return true;
        }
        if (epoch <= 10 * every) {
            return epoch % every == 0;
        }
        return epoch % (10 * every) == 0;
    }

    /** Move each unit's dot to where its direction points now. */
    private static void draw(Autoencoder model, TracedPlane plane, List<Integer> dots) {
        for (int j = 0; j < dots.size(); j++) {
            plane.move(dots.get(j), RADIUS * model.decoder[j][0], RADIUS * model.decoder[j][1]);
        }
    }

    /** How many features some living unit points along, and how many units never fire. */
    record Tally(int found, int dead) {}

    /** Fill the table of units; return how many features were found and how many units never fire. */
    private static Tally report(Autoencoder model, Measures measures, double[][] features, List<String> names,
            int count, TracedGrid table, TracedPlane plane, List<Integer> dots) {
        boolean[] found = new boolean[features.length];
        int dead = 0;
        for (int j = 0; j < dots.size(); j++) {
            int nearest = nearestFeature(model.decoder[j], features);
            double closeness = cosine(model.decoder[j], features[nearest]);
            table.setText(j, 0, names.get(nearest));
            table.set(j, 1, percent(closeness));
            table.set(j, 2, percent((double) measures.fired[j] / count));
            if (measures.fired[j] == 0) {
                dead++;
                table.mark(j, 2, "target");
                plane.mark(dots.get(j), "target");
            } else if (closeness >= MATCH) {
                found[nearest] = true;
                table.mark(j, 0, "done");
                plane.mark(dots.get(j), "done");
            }
        }
        int hits = 0;
        for (boolean hit : found) {
            if (hit) {
                hits++;
            }
        }
        return new Tally(hits, dead);
    }

    public static void run(Json input, Tracer t) {
        List<String> names = new ArrayList<>();
        for (Json name : input.get("names").asList()) {
            names.add(name.asString());
        }
        double[][] features = featureDirections(input.get("angles"));
        int units = input.get("units").asInt();
        double penalty = input.get("penalty").asDouble();
        Prng prng = new Prng(input.get("seed").asLong());
        double[][] points =
                makeActivations(prng, input.get("examples").asInt(), features, input.get("sparsity").asDouble());
        Autoencoder model = new Autoencoder(units, prng);
        t.legend("done", "On a feature's direction");
        t.legend("target", "Dead unit");

        TracedPlane plane = t.plane("directions", input.get("plane"));
        for (int i = 0; i < features.length; i++) {
            plane.add(features[i][0], features[i][1], names.get(i), "diamond");
            plane.path(names.get(i), List.of(new double[] {0.0, 0.0}, new double[] {features[i][0], features[i][1]}),
                    false, null);
        }
        List<Integer> dots = new ArrayList<>();
        List<String> unitNames = new ArrayList<>();
        for (int j = 0; j < units; j++) {
            unitNames.add("u" + (j + 1));
            dots.add(plane.add(RADIUS * model.decoder[j][0], RADIUS * model.decoder[j][1], unitNames.get(j), "dot"));
        }
        TracedPlot errorChart = t.plot("error", List.of("error"), "epoch", "reconstruction error");
        TracedPlot activeChart = t.plot("active", List.of("active"), "epoch", "units firing per point");
        t.set("penalty", penalty);
        t.set("epoch", 0);
        Measures measures = new Measures(model, points);
        errorChart.add("error", 0, measures.error);
        activeChart.add("active", 0, measures.active);

        int epochs = input.get("epochs").asInt();
        int every = input.get("every").asInt();
        double rate = input.get("rate").asDouble();
        for (int epoch = 1; epoch <= epochs; epoch++) {
            model.step(points, penalty, rate);
            if (isShown(epoch, every, epochs)) {
                t.set("epoch", epoch);
                draw(model, plane, dots);
                measures = new Measures(model, points);
                errorChart.add("error", epoch, measures.error);
                activeChart.add("active", epoch, measures.active);
            }
        }

        TracedGrid table = t.table("units", unitNames, List.of("nearest", "cosine %", "fires %"));
        Tally tally = report(model, measures, features, names, points.length, table, plane, dots);
        int found = tally.found();
        int dead = tally.dead();
        t.set("features found", found);
        t.set("dead units", dead);
        if (dead == units) {
            t.note("Every unit is dead: none fires on any point, so every point is rebuilt as the origin");
        } else if (penalty == 0.0) {
            t.note("With no penalty, nothing asks the code to be sparse and nothing ties a unit to one feature");
        } else if (found == features.length) {
            t.note("All " + found + " hidden directions are found, each by a unit of its own");
        } else if (units < features.length) {
            t.note(units + " units cannot give " + features.length + " features a direction each. Features found: "
                    + found + "; the other units sit between features or never fire");
        } else {
            t.note(found + " of " + features.length + " hidden directions are found; " + dead + " of " + units
                    + " units are dead");
        }
    }
}
