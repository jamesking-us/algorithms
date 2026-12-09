// Random forest: grow several small decision trees, each on its own resample of the data and its own random features, and let them vote.
package topics.machinelearning;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;

/** Classification trees over points of the plane, each grown on a bootstrap sample with one random feature per split. */
public final class RandomForest {
    private static final String[] AXES = {"x", "y"};

    /** What one node of a tree does: the test {@code axis < threshold}, or in a leaf (axis -1) only a prediction. */
    public record Rule(int axis, double threshold, int prediction) {}

    /** The part of the plane that reaches a node. */
    public record Box(double xLow, double xHigh, double yLow, double yHigh) {}

    private final TracedPlane plane;
    private final TracedNodes nodes;
    private final Tracer t;
    private final List<Integer> points;
    private final List<Integer> labels;
    private final int classes;
    private final int maxDepth;
    private final Prng prng;
    private final List<Rule> rules = new ArrayList<>(); // indexed by node id
    private final List<TracedNode> roots = new ArrayList<>();
    private List<String> lines = new ArrayList<>(); // the split lines of the tree being grown

    public RandomForest(TracedPlane plane, TracedNodes nodes, Tracer t, List<Integer> points, List<Integer> labels, int maxDepth, Prng prng) {
        this.plane = plane;
        this.nodes = nodes;
        this.t = t;
        this.points = points;
        this.labels = labels;
        this.classes = Collections.max(labels) + 1;
        this.maxDepth = maxDepth;
        this.prng = prng;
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

    /** The class with the most votes or points; the earliest of several equally common. */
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

    public int classes() {
        return classes;
    }

    private double coordinate(int i, int axis) {
        return axis == 0 ? plane.x(points.get(i)) : plane.y(points.get(i));
    }

    /** How many of the points belong to each class, counting a point drawn twice twice. */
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
     * The threshold on one axis, halfway between two neighbouring values, that leaves the purest two sides.
     *
     * <p>Of equally good thresholds the lowest wins. Null if every point has the same value on this axis.
     */
    private Double bestThreshold(List<Integer> members, int axis) {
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
        Double best = null;
        double bestImpurity = 0.0;
        for (int k = 0; k + 1 < values.size(); k++) {
            double threshold = (values.get(k) + values.get(k + 1)) / 2.0;
            int[] below = count(side(members, axis, threshold, true));
            int[] above = count(side(members, axis, threshold, false));
            double impurity = (sum(below) * gini(below) + sum(above) * gini(above)) / members.size();
            if (best == null || impurity < bestImpurity) {
                best = threshold;
                bestImpurity = impurity;
            }
        }
        return best;
    }

    private TracedNode leaf(List<Integer> members, int[] counts, int prediction) {
        TracedNode node = nodes.create(members.size(), Integer.toString(prediction + 1));
        node.note(counts[prediction] + " of " + members.size());
        node.mark("done");
        rules.add(new Rule(-1, 0.0, prediction));
        return node;
    }

    /** Build the subtree for the sample {@code members}, which all lie in {@code box}, and hang it under {@code parent}. */
    private TracedNode grow(List<Integer> members, Box box, int depth, TracedNode parent, String side) {
        t.enter("grow", "depth", depth, "points", members.size());
        plane.path("region", outline(box), true, "active");
        int[] counts = count(members);
        int prediction = majority(counts);
        int axis = 0;
        Double threshold = null;
        if (counts[prediction] < members.size() && depth < maxDepth) {
            // The random part of a random forest: this split may only look at one feature, drawn at random.
            axis = prng.nextInt(2);
            t.set("feature", AXES[axis]);
            threshold = bestThreshold(members, axis);
        }
        if (threshold == null) {
            TracedNode leaf = leaf(members, counts, prediction);
            parent.setChild(side, leaf);
            t.exit();
            return leaf;
        }

        double cut = threshold;
        String test = AXES[axis] + " < " + decimal(cut);
        TracedNode node = nodes.create(members.size(), test);
        rules.add(new Rule(axis, cut, prediction));
        parent.setChild(side, node);
        String name = "tree " + (roots.size() + 1) + ": " + test;
        lines.add(name);
        plane.path(name, boundary(axis, cut, box), false, null);

        List<Integer> below = side(members, axis, cut, true);
        List<Integer> above = side(members, axis, cut, false);
        if (axis == 0) {
            grow(below, new Box(box.xLow(), cut, box.yLow(), box.yHigh()), depth + 1, node, "left");
            grow(above, new Box(cut, box.xHigh(), box.yLow(), box.yHigh()), depth + 1, node, "right");
        } else {
            grow(below, new Box(box.xLow(), box.xHigh(), box.yLow(), cut), depth + 1, node, "left");
            grow(above, new Box(box.xLow(), box.xHigh(), cut, box.yHigh()), depth + 1, node, "right");
        }
        t.exit();
        return node;
    }

    /** The node that gathers the trees' votes is not a test. */
    public void addVoteNode() {
        rules.add(new Rule(-1, 0.0, 0));
    }

    public TracedNode root(int k) {
        return roots.get(k);
    }

    /** Grow one more tree on a bootstrap sample: n points drawn at random with replacement. Returns which were drawn. */
    public boolean[] plant(TracedNode vote, Box whole) {
        List<Integer> sample = new ArrayList<>();
        for (int k = 0; k < points.size(); k++) {
            sample.add(prng.nextInt(points.size()));
        }
        boolean[] drawn = new boolean[points.size()];
        for (int i : sample) {
            drawn[i] = true;
        }
        // Points never drawn are "out of bag": this tree does not see them.
        List<Integer> out = new ArrayList<>();
        for (int i = 0; i < points.size(); i++) {
            if (!drawn[i]) {
                out.add(points.get(i));
            }
        }
        plane.markAll(points, "idle");
        plane.markAll(out, "rejected");
        t.set("out of bag", out.size());
        lines = new ArrayList<>();
        TracedNode root = grow(sample, whole, 0, vote, "tree " + (roots.size() + 1));
        roots.add(root);
        plane.path("region", List.of(), false, null);
        for (String name : lines) {
            plane.path(name, List.of(), false, null);
        }
        return drawn;
    }

    /** Walk one tree from its root to a leaf, going left whenever the node's test passes. A non-null {@code name} shows the walk. */
    public int predictTree(TracedNode root, double x, double y, String name) {
        TracedNode node = root;
        while (true) {
            if (name != null) {
                nodes.pointer(name, node);
            }
            Rule rule = rules.get(node.id());
            if (rule.axis() < 0) {
                return rule.prediction();
            }
            double value = rule.axis() == 0 ? x : y;
            node = value < rule.threshold() ? node.left() : node.right();
        }
    }

    /** The fraction of the trees so far that vote for class 2 at (x, y). */
    public double share(double x, double y) {
        int votes = 0;
        for (TracedNode root : roots) {
            if (predictTree(root, x, y, null) == 1) {
                votes++;
            }
        }
        return (double) votes / roots.size();
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("data", input.get("plane"));
        List<Integer> points = new ArrayList<>();
        List<Integer> labels = new ArrayList<>();
        for (Json item : input.get("points").asList()) {
            int label = item.get(2).asInt();
            int point = plane.add(item.get(0).asDouble(), item.get(1).asDouble());
            plane.group(point, label);
            points.add(point);
            labels.add(label);
        }
        int trees = input.get("trees").asInt();
        TracedNodes nodes = t.nodes("forest", "tree");
        List<Json> queries = input.get("queries").asList();
        List<String> rows = new ArrayList<>();
        for (int q = 0; q < queries.size(); q++) {
            rows.add("query " + (q + 1));
        }
        List<String> columns = new ArrayList<>();
        for (int k = 0; k < trees; k++) {
            columns.add("tree " + (k + 1));
        }
        columns.add("forest");
        TracedGrid votes = t.table("votes", rows, columns);
        int maxDepth = input.get("max_depth").asInt();
        t.set("depth limit", maxDepth);

        RandomForest forest = new RandomForest(plane, nodes, t, points, labels, maxDepth, new Prng(input.get("seed").asLong()));
        TracedNode vote = nodes.create(trees, "vote");
        forest.addVoteNode();
        Box whole = new Box(plane.xMin(), plane.xMax(), plane.yMin(), plane.yMax());
        List<boolean[]> inBag = new ArrayList<>();
        for (int k = 0; k < trees; k++) {
            t.set("tree", k + 1);
            inBag.add(forest.plant(vote, whole));
            plane.setField(21, 21, forest::share, false);
        }
        plane.markAll(points, "idle");
        t.set("feature", null);

        // Each point is judged by the trees that never saw it: an honest estimate of the error on new data.
        int wrong = 0;
        int judged = 0;
        for (int i = 0; i < points.size(); i++) {
            int[] ballot = new int[forest.classes()];
            for (int k = 0; k < trees; k++) {
                if (!inBag.get(k)[i]) {
                    ballot[forest.predictTree(forest.root(k), plane.x(points.get(i)), plane.y(points.get(i)), null)]++;
                }
            }
            if (sum(ballot) > 0) {
                judged++;
                if (majority(ballot) != labels.get(i)) {
                    wrong++;
                }
            }
        }
        t.set("out of bag", null);
        t.set("out-of-bag errors", wrong + " of " + judged);

        for (int q = 0; q < queries.size(); q++) {
            double x = queries.get(q).get(0).asDouble();
            double y = queries.get(q).get(1).asDouble();
            int query = plane.add(x, y, "query " + (q + 1), "diamond");
            int[] ballot = new int[forest.classes()];
            for (int k = 0; k < trees; k++) {
                int choice = forest.predictTree(forest.root(k), x, y, "query");
                votes.set(q, k, choice + 1);
                ballot[choice]++;
            }
            int winner = majority(ballot);
            votes.set(q, trees, winner + 1);
            votes.mark(q, trees, "done");
            plane.group(query, winner);
        }
        if (!queries.isEmpty()) {
            nodes.drop("query");
        }
    }
}
