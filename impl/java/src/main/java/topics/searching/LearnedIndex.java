// Learned index: a model of "where in the sorted array is this key?" in place of a search tree.
//
// Fit a straight line of position against key by least squares and record the largest error it makes on
// the stored keys. A lookup predicts a position and binary-searches only the window of that many slots
// either side. The two-stage version uses the first line to choose one of a few second-stage lines, each
// fitted to its own stretch of keys and each with its own, smaller, error bound.
package topics.searching;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedGrid;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LearnedIndex {
    private static final int KEYS = 0, ERROR = 1; // columns of the models table

    /** position = slope * key + intercept, fitted to {@code count} keys, and wrong by at most {@code error} slots on them. */
    public static final class Line {
        final double slope;
        final double intercept;
        final int count;
        int error;

        Line(double slope, double intercept, int count) {
            this.slope = slope;
            this.intercept = intercept;
            this.count = count;
        }
    }

    /** The slot the line predicts for a key, rounded and kept inside an array of {@code size} slots. */
    public static int predict(Line line, int key, int size) {
        double p = line.slope * key + line.intercept;
        if (p <= 0.0) {
            return 0;
        }
        if (p >= size - 1) {
            return size - 1;
        }
        return (int) (p + 0.5);
    }

    /** The least-squares line through the points (keys[i], i) for the {@code count} slots from {@code first} on. */
    public static Line fit(int[] keys, int first, int count, int size) {
        if (count == 0) {
            return new Line(0.0, 0.0, 0);
        }
        double meanKey = 0.0;
        double meanSlot = 0.0;
        for (int i = first; i < first + count; i++) {
            meanKey += keys[i];
            meanSlot += i;
        }
        meanKey /= count;
        meanSlot /= count;
        double spread = 0.0; // the sum of (key - mean)^2
        double together = 0.0; // the sum of (key - mean) * (slot - mean)
        for (int i = first; i < first + count; i++) {
            spread += (keys[i] - meanKey) * (keys[i] - meanKey);
            together += (keys[i] - meanKey) * (i - meanSlot);
        }
        double slope = spread > 0.0 ? together / spread : 0.0;
        Line line = new Line(slope, meanSlot - slope * meanKey, count);
        for (int i = first; i < first + count; i++) {
            int miss = Math.abs(i - predict(line, keys[i], size));
            if (miss > line.error) {
                line.error = miss;
            }
        }
        return line;
    }

    private final Tracer t;
    private final TracedPlane plane;
    private final int stages;
    private final int leaves;
    private int size;
    private final TracedArray keys;
    private final TracedGrid models;
    private final List<Integer> points = new ArrayList<>();
    private Line root = new Line(0.0, 0.0, 0);
    private List<Line> leafLines = new ArrayList<>();
    private int trainedSize;
    private int stale; // inserts since the models were fitted
    private int slack; // how many of those the error bounds have been widened for
    private final int[] probes = {0, 0, 0}; // by binary search, by the one line, by the two stages
    private List<Integer> marked = new ArrayList<>(); // slots marked as found or missed
    private int lastProbes; // the number of keys the last search looked at

    public LearnedIndex(int[] initial, int capacity, int stages, int leaves, TracedPlane plane, Tracer t) {
        this.t = t;
        this.plane = plane;
        this.stages = stages;
        this.leaves = leaves;
        this.size = initial.length;
        int[] slots = new int[capacity];
        System.arraycopy(initial, 0, slots, 0, initial.length);
        this.keys = t.array("keys", slots);
        if (capacity > initial.length) {
            keys.extent(initial.length, capacity);
        }
        List<String> rows = new ArrayList<>();
        if (stages == 2) {
            rows.add("one line");
            for (int leaf = 0; leaf < leaves; leaf++) {
                rows.add("leaf " + leaf);
            }
        } else {
            rows.add("line");
        }
        this.models = t.table("models", rows, List.of("keys", "max error"));
        for (int i = 0; i < initial.length; i++) {
            points.add(plane.add(initial[i], i));
        }
        train();
    }

    /** Inserts since the models were fitted. */
    public int stale() {
        return stale;
    }

    private int[] stored() {
        int[] now = new int[size];
        for (int i = 0; i < size; i++) {
            now[i] = keys.peek(i);
        }
        return now;
    }

    /** The line between two keys, moved up by {@code shift} slots, for drawing. */
    private static List<double[]> segment(Line line, int low, int high, int shift) {
        return List.of(new double[] {low, line.slope * low + line.intercept + shift},
                new double[] {high, line.slope * high + line.intercept + shift});
    }

    private void showRoot() {
        int[] now = stored();
        int bound = root.error + slack;
        models.set(0, KEYS, root.count);
        models.set(0, ERROR, bound);
        plane.path("line", segment(root, now[0], now[now.length - 1], 0), false, "active");
        plane.path("upper bound", segment(root, now[0], now[now.length - 1], bound), false, "frontier");
        plane.path("lower bound", segment(root, now[0], now[now.length - 1], -bound), false, "frontier");
    }

    /** Fit the line to the keys as they are now and, with two stages, a line for each leaf. */
    public void train() {
        int[] now = stored();
        trainedSize = size;
        stale = 0;
        slack = 0;
        root = fit(now, 0, size, size);
        showRoot();
        leafLines = new ArrayList<>();
        if (stages == 2) {
            // The first line is never steeper downhill than flat, so the keys of one leaf are next to each other.
            int start = 0;
            for (int leaf = 0; leaf < leaves; leaf++) {
                int end = start;
                while (end < size && leafOf(now[end]) == leaf) {
                    end++;
                }
                Line line = fit(now, start, end - start, size);
                leafLines.add(line);
                models.set(1 + leaf, KEYS, line.count);
                models.set(1 + leaf, ERROR, line.error);
                for (int i = start; i < end; i++) {
                    plane.group(points.get(i), leaf);
                }
                if (end > start) {
                    plane.path("leaf " + leaf, segment(line, now[start], now[end - 1], 0), false, "path");
                } else {
                    plane.path("leaf " + leaf, List.of(), false, null);
                }
                start = end;
            }
        }
    }

    /** The second-stage line the first line sends a key to. */
    private int leafOf(int key) {
        return predict(root, key, trainedSize) * leaves / trainedSize;
    }

    /** Binary search for the key in slots lo..hi. Returns its slot, or -1; {@code lastProbes} counts the keys looked at. */
    private int search(String name, int key, int from, int to) {
        int lo = from;
        int hi = to;
        int count = 0;
        int found = -1;
        keys.range(name, lo, hi);
        while (lo <= hi && found < 0) {
            int mid = (lo + hi) / 2;
            count++;
            int value = keys.get(mid);
            if (value == key) {
                found = mid;
            } else if (value < key) {
                lo = mid + 1;
                keys.range(name, lo, hi);
            } else {
                hi = mid - 1;
                keys.range(name, lo, hi);
            }
        }
        keys.range(name, 0, -1);
        lastProbes = count;
        return found;
    }

    /** Predict a slot for the key and search only within {@code bound} slots of it. */
    private int window(String name, int key, Line line, int bound) {
        int guess = predict(line, key, size);
        keys.pointer("predicted", guess);
        int lo = guess - bound > 0 ? guess - bound : 0;
        int hi = guess + bound < size - 1 ? guess + bound : size - 1;
        int found = search(name, key, lo, hi);
        keys.pointer("predicted", -1);
        return found;
    }

    /**
     * Look the key up by binary search, by the one line and, with two stages, by a leaf's line. Returns the slot
     * each of them found, -1 for none.
     */
    public List<Integer> lookup(int key) {
        t.set("looking for", key);
        int found = search("binary search", key, 0, size - 1);
        List<Integer> answers = new ArrayList<>();
        answers.add(found);
        probes[0] += lastProbes;
        t.set("probes: binary search", probes[0]);
        found = window("one line", key, root, root.error + slack);
        answers.add(found);
        probes[1] += lastProbes;
        t.set("probes: one line", probes[1]);
        if (stages == 2) {
            Line line = leafLines.get(leafOf(key));
            if (line.count == 0) {
                found = -1; // no stored key is sent to this leaf, so this one is not stored
                lastProbes = 0;
            } else {
                found = window("two stages", key, line, line.error);
            }
            answers.add(found);
            probes[2] += lastProbes;
            t.set("probes: two stages", probes[2]);
        }
        int last = answers.get(answers.size() - 1);
        int plain = answers.get(0);
        if (last >= 0) {
            keys.mark(last, "done");
            marked.add(last);
        } else if (plain >= 0) {
            keys.mark(plain, "target");
            marked.add(plain);
            t.note(key + " is stored in slot " + plain
                    + ", but the model looked only where its old error bound allowed: the key is missed");
        }
        return answers;
    }

    /** Put a new key in its sorted place. Every later key moves up one slot, and the models know nothing of it. */
    public void insert(int key) {
        for (int i : marked) {
            keys.mark(i, "idle"); // the marks would stay behind while the keys move on
        }
        marked = new ArrayList<>();
        int at = 0;
        while (at < size && keys.peek(at) < key) {
            at++;
        }
        for (int i = size; i > at; i--) {
            keys.set(i, keys.peek(i - 1));
        }
        keys.set(at, key);
        size++;
        for (int i = at; i < points.size(); i++) {
            plane.move(points.get(i), plane.x(points.get(i)), i + 1);
        }
        points.add(at, plane.add(key, at));
        stale++;
        if (stages == 2) {
            t.note("A leaf's bound says nothing about a new key at its edge, so the two-stage model is fitted again");
            train();
        }
    }

    /** Allow for the inserts since training: each moved a stored key by at most one slot. */
    public void widen() {
        slack = stale;
        showRoot();
    }

    public static void run(Json input, Tracer t) {
        t.legend("active", "Fitted line");
        t.legend("frontier", "Error bound");
        t.legend("path", "Second-stage line");
        t.legend("done", "Found");
        t.legend("target", "Stored, but missed");
        List<Json> operations = input.get("operations").asList();
        int inserts = 0;
        for (Json operation : operations) {
            if (operation.get(0).asString().equals("insert")) {
                inserts++;
            }
        }
        TracedPlane plane = t.plane("positions", input.get("plane"));
        int[] keys = input.get("keys").asIntArray();
        LearnedIndex index = new LearnedIndex(keys, keys.length + inserts, input.get("stages").asInt(),
                input.get("leaves").asInt(), plane, t);
        for (Json operation : operations) {
            switch (operation.get(0).asString()) {
                case "lookup" -> index.lookup(operation.get(1).asInt());
                case "insert" -> {
                    t.note("Insert " + operation.get(1).asInt() + ": the keys after it each move up one slot");
                    index.insert(operation.get(1).asInt());
                }
                case "widen" -> {
                    t.note("Widen the error bound by " + index.stale() + ", the number of inserts since the line was fitted");
                    index.widen();
                }
                case "retrain" -> {
                    t.note("Fit the model again to the keys as they are now");
                    index.train();
                }
                default -> throw new IllegalArgumentException("unknown operation");
            }
        }
    }
}
