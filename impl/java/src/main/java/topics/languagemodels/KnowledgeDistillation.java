// Knowledge distillation: a small student model learns from a teacher's whole probability table, not only from its top answer.
//
// The teacher is given: a table of scores, one per class, for every point. The student is softmax
// regression. It is trained twice from the same start: once on hard labels (the teacher's top class
// and nothing else) and once on the teacher's probabilities softened by a temperature.
package topics.languagemodels;

import algoviz.Fmath;
import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.TracedPlot;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class KnowledgeDistillation {
    private KnowledgeDistillation() {}

    // The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
    private static final String[] COLOURS = {"tree", "active", "done"};
    private static final int LOSS = 0, WRONG = 1; // the columns of the results table

    private static double largest(double[] values) {
        double top = values[0];
        for (double value : values) {
            if (value > top) {
                top = value;
            }
        }
        return top;
    }

    /** The softmax of scores / temperature. A temperature above 1 moves probability from the top class to the others. */
    public static double[] soften(double[] scores, double temperature) {
        double top = largest(scores);
        double[] p = new double[scores.length];
        for (int k = 0; k < scores.length; k++) {
            p[k] = Fmath.exp((scores[k] - top) / temperature);
        }
        double total = 0.0;
        for (double value : p) {
            total += value;
        }
        for (int k = 0; k < p.length; k++) {
            p[k] /= total;
        }
        return p;
    }

    /** The class with the highest score; the earliest of several equal. */
    public static int topClass(double[] scores) {
        int best = 0;
        for (int k = 1; k < scores.length; k++) {
            if (scores[k] > scores[best]) {
                best = k;
            }
        }
        return best;
    }

    /** Each class's score w_x·x + w_y·y + b at a position. Each row of weights is w_x, w_y, b. */
    public static double[] studentScores(double[][] weights, double x, double y) {
        double[] z = new double[weights.length];
        for (int k = 0; k < weights.length; k++) {
            z[k] = weights[k][0] * x + weights[k][1] * y + weights[k][2];
        }
        return z;
    }

    /**
     * How far the student is from the teacher on these points: the average cross-entropy between
     * the teacher's probabilities and the student's, both at temperature 1.
     */
    public static double distance(double[][] weights, List<double[]> points, List<double[]> teacher) {
        double total = 0.0;
        for (int i = 0; i < points.size(); i++) {
            double[] z = studentScores(weights, points.get(i)[0], points.get(i)[1]);
            double top = largest(z);
            double spread = 0.0;
            for (double score : z) {
                spread += Fmath.exp(score - top);
            }
            double logSum = top + Fmath.log(spread);
            double[] q = soften(teacher.get(i), 1.0);
            for (int k = 0; k < z.length; k++) {
                total += q[k] * (logSum - z[k]); // -q_k · log p_k, written so that it never asks for log(0)
            }
        }
        return total / points.size();
    }

    /** The part of a convex polygon where a·x + b·y + c &gt;= 0 (one step of Sutherland-Hodgman). */
    public static List<double[]> clip(List<double[]> polygon, double a, double b, double c) {
        List<double[]> kept = new ArrayList<>();
        for (int k = 0; k < polygon.size(); k++) {
            double[] p = polygon.get(k);
            double[] q = polygon.get((k + 1) % polygon.size());
            double pSide = a * p[0] + b * p[1] + c;
            double qSide = a * q[0] + b * q[1] + c;
            if (pSide >= 0.0) {
                kept.add(p);
            }
            if ((pSide >= 0.0) != (qSide >= 0.0)) {
                double share = pSide / (pSide - qSide);
                kept.add(new double[] {p[0] + share * (q[0] - p[0]), p[1] + share * (q[1] - p[1])});
            }
        }
        return kept;
    }

    /** Where class k scores at least as high as every other class: the plane cut by one line per rival. */
    public static List<double[]> region(TracedPlane plane, double[][] weights, int k) {
        List<double[]> polygon = List.of(
                new double[] {plane.xMin(), plane.yMin()}, new double[] {plane.xMax(), plane.yMin()},
                new double[] {plane.xMax(), plane.yMax()}, new double[] {plane.xMin(), plane.yMax()});
        for (int j = 0; j < weights.length; j++) {
            if (j != k && !polygon.isEmpty()) {
                polygon = clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1],
                        weights[k][2] - weights[j][2]);
            }
        }
        return polygon.size() >= 3 ? polygon : List.of();
    }

    /** What a training run needs besides its targets: the data and the step sizes. */
    public static final class Task {
        final List<double[]> points = new ArrayList<>();
        final List<double[]> teacher = new ArrayList<>(); // the teacher's scores for each training point
        final List<double[]> heldOut = new ArrayList<>();
        final List<double[]> heldOutTeacher = new ArrayList<>();
        double rate;
        int epochs;
        int every = 1;
    }

    /**
     * Gradient descent from all-zero weights on the cross-entropy between `targets` and the student's
     * probabilities at `temperature`. Returns the weights, one row (w_x, w_y, b) per class.
     */
    public static double[][] train(String name, List<double[]> targets, double temperature, Task task, TracedPlane plane,
            TracedPlot chart, Tracer t) {
        int n = task.points.size();
        int classes = targets.get(0).length;
        double[][] weights = new double[classes][3];
        for (int epoch = 1; epoch <= task.epochs; epoch++) {
            chart.add(name, epoch - 1, distance(weights, task.heldOut, task.heldOutTeacher));
            double[][] slopes = new double[classes][3];
            for (int i = 0; i < n; i++) {
                double x = task.points.get(i)[0];
                double y = task.points.get(i)[1];
                double[] p = soften(studentScores(weights, x, y), temperature);
                for (int k = 0; k < classes; k++) {
                    // Softened scores have slopes 1/T as large; the customary factor T² keeps the step size comparable.
                    double error = (p[k] - targets.get(i)[k]) * temperature;
                    slopes[k][0] += error * x;
                    slopes[k][1] += error * y;
                    slopes[k][2] += error;
                }
            }
            for (int k = 0; k < classes; k++) {
                for (int m = 0; m < 3; m++) {
                    weights[k][m] -= task.rate * slopes[k][m] / n;
                }
            }
            if (epoch % task.every == 0 || epoch == task.epochs) {
                t.set("epoch", epoch);
                for (int k = 0; k < classes; k++) {
                    plane.path(name + ", class " + (k + 1), region(plane, weights, k), true, COLOURS[k]);
                }
            }
        }
        chart.add(name, task.epochs, distance(weights, task.heldOut, task.heldOutTeacher));
        return weights;
    }

    /** Compare a trained student with the teacher on the held-out points. Returns the dots where their top classes differ. */
    public static List<Integer> judge(int row, double[][] weights, Task task, List<Integer> dots, TracedPlane plane,
            TracedGrid results) {
        List<Integer> wrong = new ArrayList<>();
        for (int i = 0; i < task.heldOut.size(); i++) {
            double[] z = studentScores(weights, task.heldOut.get(i)[0], task.heldOut.get(i)[1]);
            if (topClass(z) != topClass(task.heldOutTeacher.get(i))) {
                wrong.add(dots.get(i));
            }
        }
        if (!wrong.isEmpty()) {
            plane.markAll(wrong, "rejected");
        }
        results.setReal(row, LOSS, distance(weights, task.heldOut, task.heldOutTeacher));
        results.set(row, WRONG, wrong.size());
        return wrong;
    }

    /** The teacher's scores for one point of the input. */
    private static double[] scoresOf(Json item) {
        double[] scores = new double[item.get(2).size()];
        for (int k = 0; k < scores.length; k++) {
            scores[k] = item.get(2).get(k).asDouble();
        }
        return scores;
    }

    public static void run(Json input, Tracer t) {
        int classes = input.get("train").get(0).get(2).size();
        for (int k = 0; k < classes; k++) {
            t.legend(COLOURS[k], "Class " + (k + 1));
        }
        t.legend("rejected", "Disagrees with the teacher");
        t.legend("pivot", "Hard-label student");
        double temperature = input.get("temperature").asDouble();
        TracedPlane plane = t.plane("points", input.get("plane"));
        Task task = new Task();
        for (Json item : input.get("train").asList()) {
            double[] scores = scoresOf(item);
            int dot = plane.add(item.get(0).asDouble(), item.get(1).asDouble());
            plane.group(dot, topClass(scores));
            task.points.add(new double[] {item.get(0).asDouble(), item.get(1).asDouble()});
            task.teacher.add(scores);
        }
        List<Integer> dots = new ArrayList<>();
        for (Json item : input.get("held_out").asList()) {
            double[] scores = scoresOf(item);
            int dot = plane.add(item.get(0).asDouble(), item.get(1).asDouble(), null, "diamond");
            plane.group(dot, topClass(scores));
            task.heldOut.add(new double[] {item.get(0).asDouble(), item.get(1).asDouble()});
            task.heldOutTeacher.add(scores);
            dots.add(dot);
        }
        TracedPlot chart = t.plot("distance from the teacher", List.of("hard labels", "soft targets"), "epoch",
                "held-out cross-entropy");
        TracedGrid results = t.table("results", List.of("hard labels", "soft targets"), List.of("held-out loss", "disagreements"));
        task.rate = input.get("learning_rate").asDouble();
        task.epochs = input.get("epochs").asInt();
        task.every = input.get("every").asInt();

        // Student 1: only the teacher's top class for each point, as a 1 among 0s.
        List<double[]> hard = new ArrayList<>();
        for (double[] scores : task.teacher) {
            double[] target = new double[classes];
            target[topClass(scores)] = 1.0;
            hard.add(target);
        }
        t.set("temperature", 1);
        double[][] weights = train("hard labels", hard, 1.0, task, plane, chart, t);
        List<Integer> wrong = judge(0, weights, task, dots, plane, results);
        for (int k = 0; k < classes; k++) { // this student's regions stay on screen, in one colour, to compare with the next
            plane.path("hard labels, class " + (k + 1), region(plane, weights, k), true, "pivot");
        }

        // Student 2: the same model from the same start, on the teacher's probabilities at the temperature.
        t.note("The same student starts again from zero, now on the teacher's softened probabilities");
        if (!wrong.isEmpty()) {
            plane.markAll(wrong, "idle");
        }
        List<double[]> soft = new ArrayList<>();
        for (double[] scores : task.teacher) {
            soft.add(soften(scores, temperature));
        }
        t.set("temperature", temperature);
        weights = train("soft targets", soft, temperature, task, plane, chart, t);
        judge(1, weights, task, dots, plane, results);
    }
}
