// Decision tree: classify points by asking one "is this coordinate below that threshold?" question after another.
package topics.machinelearning;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/** A classification tree over points of the plane, grown greedily by Gini impurity. */
public final class DecisionTree {
    private static final String[] AXES = {"x", "y"};

    /** What one node of the tree does: the test {@code axis < threshold}, or in a leaf (axis -1) only a prediction. */
    public record Rule(int axis, double threshold, int prediction) {}

    /** The part of the plane that reaches a node. */
    public record Box(double xLow, double xHigh, double yLow, double yHigh) {}

    private final TracedPlane plane;
    private final TracedNodes tree;
    private final Tracer t;
    private final List<Integer> points;
    private final List<Integer> labels;
    private final int classes;
    private final int maxDepth;
    private final List<Rule> rules = new ArrayList<>(); // indexed by node id
    private int splits = 0;

    public DecisionTree(TracedPlane plane, TracedNodes tree, Tracer t, List<Integer> points, List<Integer> labels, int maxDepth) {
        this.plane = plane;
        this.tree = tree;
        this.t = t;
        this.points = points;
        this.labels = labels;
        this.classes = Collections.max(labels) + 1;
        this.maxDepth = maxDepth;
    }

    private static int sum(int[] counts) {
        int total = 0;
        for (int count : counts) {
            total += count;
        }
        return total;
    }

    /** Gini impurity: the chance that two points drawn at random from the node are of different classes. */
    public static double gini(int[] counts) {
        int total = sum(counts);
        double impurity = 1.0;
        for (int count : counts) {
            double share = (double) count / total;
            impurity -= share * share;
        }
        return impurity;
    }

    /** The class with the most points; the earliest of several equally common. */
    public static int majority(int[] counts) {
        int best = 0;
        for (int c = 0; c < counts.length; c++) {
            if (counts[c] > counts[best]) {
                best = c;
            }
        }
        return best;
    }

    /** The number to two decimal places without trailing zeros, written the same way in every language. */
    public static String decimal(double value) {
        long hundredths = (long) Math.floor(Math.abs(value) * 100.0 + 0.5);
        String text = Long.toString(hundredths / 100);
        if (hundredths % 100 != 0) {
            text += "." + (hundredths % 100 / 10);
            if (hundredths % 10 != 0) {
                text += hundredths % 10;
            }
        }
        return value < 0.0 && hundredths > 0 ? "-" + text : text;
    }

    /** The two ends of the line {@code axis = threshold} where it crosses the box. */
    private static List<double[]> boundary(int axis, double threshold, Box box) {
        if (axis == 0) {
            return List.of(new double[] {threshold, box.yLow()}, new double[] {threshold, box.yHigh()});
        }
        return List.of(new double[] {box.xLow(), threshold}, new double[] {box.xHigh(), threshold});
    }

    private static List<double[]> outline(Box box) {
        return List.of(
                new double[] {box.xLow(), box.yLow()}, new double[] {box.xHigh(), box.yLow()},
                new double[] {box.xHigh(), box.yHigh()}, new double[] {box.xLow(), box.yHigh()});
    }

    private double coordinate(int i, int axis) {
        return axis == 0 ? plane.x(points.get(i)) : plane.y(points.get(i));
    }

    /** How many of the points belong to each class. */
    private int[] count(List<Integer> members) {
        int[] counts = new int[classes];
        for (int i : members) {
            counts[labels.get(i)]++;
        }
        return counts;
    }

    /** The members on one side of a threshold: below it, or at and above it. */
    private List<Integer> side(List<Integer> members, int axis, double threshold, boolean below) {
        List<Integer> chosen = new ArrayList<>();
        for (int i : members) {
            if ((coordinate(i, axis) < threshold) == below) {
                chosen.add(i);
            }
        }
        return chosen;
    }

    /**
     * Try a threshold halfway between each two neighbouring values on each axis and keep the purest split.
     *
     * <p>The impurity of a split is the Gini impurity of its two sides, weighted by their sizes.
     * Of equally good splits the first one tried wins. Null if every point is in the same place.
     */
    private Rule bestSplit(List<Integer> members, Box box) {
        Rule best = null;
        double bestImpurity = 0.0;
        for (int axis = 0; axis < 2; axis++) {
            double[] sorted = new double[members.size()];
            for (int m = 0; m < sorted.length; m++) {
                sorted[m] = coordinate(members.get(m), axis);
            }
            Arrays.sort(sorted);
            List<Double> values = new ArrayList<>();
            for (double value : sorted) {
                if (values.isEmpty() || value != values.get(values.size() - 1)) {
                    values.add(value);
                }
            }
            for (int k = 0; k + 1 < values.size(); k++) {
                double threshold = (values.get(k) + values.get(k + 1)) / 2.0;
                int[] below = count(side(members, axis, threshold, true));
                int[] above = count(side(members, axis, threshold, false));
                double impurity = (sum(below) * gini(below) + sum(above) * gini(above)) / members.size();
                plane.path("candidate", boundary(axis, threshold, box), false, null);
                t.set("impurity", impurity);
                if (best == null || impurity < bestImpurity) {
                    best = new Rule(axis, threshold, -1);
                    bestImpurity = impurity;
                    plane.path("best so far", boundary(axis, threshold, box), false, "path");
                }
            }
        }
        if (best != null) {
            plane.path("candidate", List.of(), false, null);
            plane.path("best so far", List.of(), false, null);
            t.set("impurity", bestImpurity);
        }
        return best;
    }

    /** Build the subtree for the points {@code members}, which all lie in {@code box}, and hang it under {@code parent}. */
    public TracedNode grow(List<Integer> members, Box box, int depth, TracedNode parent, String side) {
        t.enter("grow", "depth", depth, "points", members.size());
        plane.path("region", outline(box), true, "active");
        int[] counts = count(members);
        int prediction = majority(counts);
        Rule split = null;
        if (counts[prediction] < members.size() && depth < maxDepth) {
            split = bestSplit(members, box);
        }

        if (split == null) {
            // A leaf: every point that arrives here is given the class most common among the training points.
            TracedNode leaf = tree.create(members.size(), Integer.toString(prediction + 1));
            leaf.note(counts[prediction] + " of " + members.size());
            leaf.mark("done");
            rules.add(new Rule(-1, 0.0, prediction));
            if (parent != null) {
                parent.setChild(side, leaf);
            }
            t.exit();
            return leaf;
        }

        String test = AXES[split.axis()] + " < " + decimal(split.threshold());
        TracedNode node = tree.create(members.size(), test);
        rules.add(new Rule(split.axis(), split.threshold(), prediction));
        if (parent != null) {
            parent.setChild(side, node);
        }
        splits++;
        plane.path("split " + splits + ": " + test, boundary(split.axis(), split.threshold(), box), false, null);

        // Points that pass the test go left, the rest go right, and each side is grown on its own.
        List<Integer> below = side(members, split.axis(), split.threshold(), true);
        List<Integer> above = side(members, split.axis(), split.threshold(), false);
        if (split.axis() == 0) {
            grow(below, new Box(box.xLow(), split.threshold(), box.yLow(), box.yHigh()), depth + 1, node, "left");
            grow(above, new Box(split.threshold(), box.xHigh(), box.yLow(), box.yHigh()), depth + 1, node, "right");
        } else {
            grow(below, new Box(box.xLow(), box.xHigh(), box.yLow(), split.threshold()), depth + 1, node, "left");
            grow(above, new Box(box.xLow(), box.xHigh(), split.threshold(), box.yHigh()), depth + 1, node, "right");
        }
        t.exit();
        return node;
    }

    /** Walk from the root to a leaf, going left whenever the node's test passes. A non-null {@code name} shows the walk. */
    public int predict(TracedNode root, double x, double y, String name) {
        TracedNode node = root;
        while (true) {
            if (name != null) {
                tree.pointer(name, node);
            }
            Rule rule = rules.get(node.id());
            if (rule.axis() < 0) {
                return rule.prediction();
            }
            double value = rule.axis() == 0 ? x : y;
            node = value < rule.threshold() ? node.left() : node.right();
        }
    }

    /** How many of the training points the tree gets wrong. */
    public int trainingErrors(TracedNode root) {
        int wrong = 0;
        for (int i = 0; i < points.size(); i++) {
            if (predict(root, coordinate(i, 0), coordinate(i, 1), null) != labels.get(i)) {
                wrong++;
            }
        }
        return wrong;
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<Integer> labels = new ArrayList<>();
        List<Integer> everything = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            int label = item.get(2).asInt();
            int point = plane.add(item.get(0).asDouble(), item.get(1).asDouble());
            plane.group(point, label);
            everything.add(points.size());
            points.add(point);
            labels.add(label);
        }
        TracedNodes tree = t.nodes("tree", "tree");
        int maxDepth = input.get("max_depth").asInt();
        t.set("depth limit", maxDepth);

        DecisionTree model = new DecisionTree(plane, tree, t, points, labels, maxDepth);
        Box whole = new Box(plane.xMin(), plane.xMax(), plane.yMin(), plane.yMax());
        TracedNode root = model.grow(everything, whole, 0, null, "");
        plane.path("region", List.of(), false, null);
        t.set("impurity", null);
        t.set("training errors", model.trainingErrors(root));

        List<Json> queries = input.get("queries").asList();
        for (Json at : queries) {
            int query = plane.add(at.get(0).asDouble(), at.get(1).asDouble(), "query", "diamond");
            int answer = model.predict(root, at.get(0).asDouble(), at.get(1).asDouble(), "query");
            plane.group(query, answer);
        }
        if (!queries.isEmpty()) {
            tree.drop("query");
        }
    }
}
