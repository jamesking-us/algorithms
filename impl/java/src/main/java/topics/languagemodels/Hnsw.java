// HNSW: an index for approximate nearest-neighbour search. Every point is linked to a few near
// neighbours in layer 0, and a random few points are also linked in sparser layers above. A search
// hops greedily through the upper layers, then explores layer 0 with a small beam.
package topics.languagemodels;

import algoviz.Json;
import algoviz.Prng;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * A hierarchical navigable small world graph over points in the plane.
 *
 * <p>A point has at most {@code m} links in each upper layer and 2 x m in layer 0. Links go both ways.
 */
public final class Hnsw {
    private static final String NAMES = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";

    private final Tracer t;
    private final int m;
    private final int efConstruction;
    private final Prng prng;
    private final List<TracedPlane> planes = new ArrayList<>();
    private final List<Double> xs = new ArrayList<>();
    private final List<Double> ys = new ArrayList<>();
    private final List<List<List<Integer>>> links = new ArrayList<>(); // links[layer][p]: p's neighbours there
    private final List<List<Integer>> dot = new ArrayList<>(); // dot[layer][p]: p's number on that layer's plane
    private int entry = -1; // where every search starts: a point of the top layer in use
    private int top = -1; // the top layer in use
    private double[] far = new double[0]; // squared distance from the query of the search in progress, or -1
    private final int[] marker; // the query's dot on each plane
    private int measured = 0;

    public Hnsw(Tracer t, int extent, int layers, int m, int efConstruction, Prng prng) {
        this.t = t;
        this.m = m;
        this.efConstruction = efConstruction;
        this.prng = prng;
        // One plane for each layer, the top layer first. Each is the square from 0 to `extent`.
        for (int layer = layers - 1; layer >= 0; layer--) {
            Json spec = Json.parse("{\"x_min\": 0, \"x_max\": " + extent + ", \"y_min\": 0, \"y_max\": " + extent
                    + ", \"x_label\": \"layer " + layer + "\"}");
            planes.add(0, t.plane("layer " + layer, spec));
        }
        for (int layer = 0; layer < layers; layer++) {
            links.add(new ArrayList<>());
            dot.add(new ArrayList<>());
        }
        marker = new int[layers];
        Arrays.fill(marker, -1);
    }

    // -- distances -----------------------------------------------------------------

    /** The squared distance between two points of the index. */
    private double between(int a, int b) {
        double dx = xs.get(a) - xs.get(b);
        double dy = ys.get(a) - ys.get(b);
        return dx * dx + dy * dy;
    }

    /** Work out how far point p is from the query, unless this search has done so already. */
    private void measure(int p, double qx, double qy, int layer) {
        if (far[p] >= 0.0) {
            return;
        }
        double dx = xs.get(p) - qx;
        double dy = ys.get(p) - qy;
        far[p] = dx * dx + dy * dy;
        measured++;
        planes.get(layer).pair(marker[layer], dot.get(layer).get(p));
        t.set("distances measured", measured);
    }

    /** Is a nearer the query than b? Of two equally near, the one added first counts as nearer. */
    private boolean nearer(int a, int b) {
        return far[a] < far[b] || (far[a] == far[b] && a < b);
    }

    /** Insert p into a list kept nearest first. */
    private void putInOrder(List<Integer> items, int p) {
        int place = items.size();
        while (place > 0 && nearer(p, items.get(place - 1))) {
            place--;
        }
        items.add(place, p);
    }

    // -- searching one layer -------------------------------------------------------

    /**
     * The up to {@code ef} nearest points to the query that a walk from {@code entries} finds in one layer, nearest first.
     *
     * <p>{@code beam} holds the best found so far and {@code candidates} the points whose links are still to
     * be followed. With ef = 1 this is a greedy walk: move to a nearer neighbour until there is none.
     */
    private List<Integer> searchLayer(double qx, double qy, List<Integer> entries, int ef, int layer) {
        TracedPlane plane = planes.get(layer);
        List<Integer> dots = dot.get(layer);
        boolean[] seen = new boolean[xs.size()];
        List<Integer> beam = new ArrayList<>();
        List<Integer> candidates = new ArrayList<>();
        for (int p : entries) {
            measure(p, qx, qy, layer);
            seen[p] = true;
            putInOrder(beam, p);
            putInOrder(candidates, p);
            plane.mark(dots.get(p), "frontier");
        }
        while (!candidates.isEmpty()) {
            int c = candidates.remove(0);
            if (beam.size() >= ef && nearer(beam.get(beam.size() - 1), c)) {
                break; // every point still waiting is farther than the worst of the beam
            }
            plane.mark(dots.get(c), "active");
            for (int e : links.get(layer).get(c)) {
                if (seen[e]) {
                    continue;
                }
                seen[e] = true;
                measure(e, qx, qy, layer);
                if (beam.size() < ef || nearer(e, beam.get(beam.size() - 1))) {
                    putInOrder(beam, e);
                    putInOrder(candidates, e);
                    plane.mark(dots.get(e), "frontier");
                    if (beam.size() > ef) {
                        int dropped = beam.remove(beam.size() - 1);
                        if (dropped != c) {
                            plane.mark(dots.get(dropped), "visited");
                        }
                    }
                } else {
                    plane.mark(dots.get(e), "visited");
                }
            }
            plane.mark(dots.get(c), beam.contains(c) ? "frontier" : "visited");
        }
        return beam;
    }

    // -- building ------------------------------------------------------------------

    /** The top layer of a new point: one layer higher with probability 1/m, again and again. */
    private int tossLevel() {
        int level = 0;
        while (level < planes.size() - 1 && prng.nextInt(m) == 0) {
            level++;
        }
        return level;
    }

    private int capacity(int layer) {
        return layer == 0 ? 2 * m : m;
    }

    /** A link's name, the same whichever end it is seen from. */
    private static String linkName(int a, int b) {
        return NAMES.charAt(Math.min(a, b)) + "-" + NAMES.charAt(Math.max(a, b));
    }

    private void link(int a, int b, int layer) {
        links.get(layer).get(a).add(b);
        links.get(layer).get(b).add(a);
        planes.get(layer).path(linkName(a, b),
                List.of(new double[] {xs.get(a), ys.get(a)}, new double[] {xs.get(b), ys.get(b)}), false, null);
    }

    private void unlink(int a, int b, int layer) {
        links.get(layer).get(a).remove(Integer.valueOf(b));
        links.get(layer).get(b).remove(Integer.valueOf(a));
        planes.get(layer).path(linkName(a, b), List.of(), false, null);
    }

    /** Link the new point p to e. If e then has too many links, it gives up its longest one. */
    private void connect(int p, int e, int layer) {
        link(p, e, layer);
        List<Integer> from = links.get(layer).get(e);
        if (from.size() > capacity(layer)) {
            int longest = from.get(0);
            for (int other : from) {
                if (between(e, other) >= between(e, longest)) {
                    longest = other;
                }
            }
            unlink(e, longest, layer);
        }
    }

    /** Add a point: toss for its top layer, find its nearest neighbours in each of its layers, link to them. */
    public int insert(double x, double y) {
        int p = xs.size();
        xs.add(x);
        ys.add(y);
        int level = tossLevel();
        for (int layer = 0; layer < planes.size(); layer++) {
            links.get(layer).add(new ArrayList<>());
            dot.get(layer).add(-1);
        }
        for (int layer = level; layer >= 0; layer--) {
            dot.get(layer).set(p, planes.get(layer).add(x, y, String.valueOf(NAMES.charAt(p)), "dot"));
        }
        if (entry < 0) {
            entry = p;
            top = level;
            return p;
        }

        far = new double[xs.size()];
        Arrays.fill(far, -1.0);
        List<Integer> nearest = List.of(entry);
        t.pause(); // the searches of an insertion are not shown; the query at the end is shown in full
        for (int layer = top; layer > level; layer--) {
            nearest = searchLayer(x, y, nearest, 1, layer);
        }
        t.resume();
        for (int layer = Math.min(level, top); layer >= 0; layer--) {
            t.pause();
            nearest = searchLayer(x, y, nearest, efConstruction, layer);
            t.resume();
            for (int i = 0; i < m && i < nearest.size(); i++) {
                connect(p, nearest.get(i), layer);
            }
        }
        if (level > top) {
            entry = p;
            top = level;
        }
        return p;
    }

    // -- querying ------------------------------------------------------------------

    /** The up to {@code ef} nearest points the index finds for the query, nearest first. */
    public List<Integer> search(double qx, double qy, int ef) {
        far = new double[xs.size()];
        Arrays.fill(far, -1.0);
        measured = 0;
        for (int layer = top; layer >= 0; layer--) {
            marker[layer] = planes.get(layer).add(qx, qy, "q", "diamond");
            planes.get(layer).mark(marker[layer], "target");
        }
        List<Integer> nearest = List.of(entry);
        for (int layer = top; layer > 0; layer--) {
            nearest = searchLayer(qx, qy, nearest, 1, layer);
        }
        return searchLayer(qx, qy, nearest, ef, 0);
    }

    public static void run(Json input, Tracer t) {
        t.legend("frontier", "In the beam");
        t.legend("active", "Following its links");
        t.legend("visited", "Measured and passed over");
        t.legend("path", "Answer");
        t.legend("done", "True nearest, missed");
        t.legend("target", "Query");
        Hnsw index = new Hnsw(t, input.get("extent").asInt(), input.get("layers").asInt(), input.get("m").asInt(),
                input.get("ef_construction").asInt(), new Prng(input.get("seed").asLong()));
        for (Json point : input.get("points").asList()) {
            index.insert(point.get(0).asDouble(), point.get(1).asDouble());
        }
        int count = index.xs.size();
        t.set("points", count);
        if (index.entry < 0) {
            return;
        }

        double qx = input.get("query").get(0).asDouble();
        double qy = input.get("query").get(1).asDouble();
        int ef = input.get("ef").asInt();
        t.set("ef", ef);
        List<Integer> found = index.search(qx, qy, ef);
        int answer = found.get(0);
        index.planes.get(0).mark(index.dot.get(0).get(answer), "path");

        // Brute force for comparison: measure every point. Only a strictly nearer one counts as a miss.
        List<Double> xs = index.xs;
        List<Double> ys = index.ys;
        int truth = answer;
        for (int p = 0; p < count; p++) {
            double dp = (xs.get(p) - qx) * (xs.get(p) - qx) + (ys.get(p) - qy) * (ys.get(p) - qy);
            double dt = (xs.get(truth) - qx) * (xs.get(truth) - qx) + (ys.get(truth) - qy) * (ys.get(truth) - qy);
            if (dp < dt) {
                truth = p;
            }
        }
        t.set("brute force measures", count);
        if (truth == answer) {
            t.note(NAMES.charAt(answer) + " is the true nearest neighbour, found after measuring " + index.measured + " of "
                    + count + " points");
        } else {
            index.planes.get(0).mark(index.dot.get(0).get(truth), "done");
            t.note("The search settled on " + NAMES.charAt(answer) + ", but " + NAMES.charAt(truth)
                    + " is nearer: no link led from the beam to it");
        }
    }
}
