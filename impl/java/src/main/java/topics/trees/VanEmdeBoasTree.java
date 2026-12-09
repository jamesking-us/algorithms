// A van Emde Boas tree: a set of integers below u split into sqrt(u) clusters of sqrt(u), plus a summary of which clusters are in use, so insert and successor take O(log log u).
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class VanEmdeBoasTree {
    /**
     * One van Emde Boas structure over the universe 0..u-1, u = 2, 4, 16, 256, ...
     *
     * <p>Its box shows its minimum and maximum (one number if they are equal, none if it is empty).
     * The minimum is kept only here; every other value x is also in cluster high(x), as low(x). The
     * summary is a structure over 0..sqrt(u)-1 holding the numbers of the clusters in use. Clusters
     * and the summary are made the first time something goes into them.
     */
    private static final class Veb {
        final int u;
        final int rootU; // sqrt(u): u is 2 to the power of a power of two
        final TracedNode box;
        Veb summary;
        final Veb[] clusters;

        Veb(TracedNodes nodes, int u) {
            this.u = u;
            int root = 2;
            while (root * root < u) {
                root *= root;
            }
            rootU = root;
            box = nodes.createKeys(List.of());
            box.note("u=" + u);
            clusters = new Veb[u > 2 ? rootU : 0];
        }

        boolean empty() {
            return box.keyCount() == 0;
        }

        int minimum() {
            return box.key(0);
        }

        int maximum() {
            return box.key(box.keyCount() - 1);
        }

        void setMinMax(int lo, int hi) {
            box.setKeys(lo == hi ? List.of(lo) : List.of(lo, hi));
        }

        /** Which cluster x belongs to. */
        int high(int x) {
            return x / rootU;
        }

        /** Where x is within its cluster. */
        int low(int x) {
            return x % rootU;
        }

        int index(int high, int low) {
            return high * rootU + low;
        }
    }

    private final Tracer t;
    private final TracedNodes nodes;
    private final Veb root;
    private final List<TracedNode> marked = new ArrayList<>(); // boxes the last operation visited

    public VanEmdeBoasTree(Tracer t, int universe) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
        root = new Veb(nodes, universe);
        nodes.pointer("root", root.box);
    }

    public void insert(int x) {
        clearMarks();
        t.note("Insert " + x);
        insert(root, x);
    }

    private void insert(Veb v, int x) {
        visit(v);
        if (v.empty()) {
            v.setMinMax(x, x); // an empty structure takes x as its minimum and maximum, and nothing below changes
            return;
        }
        int lo = v.minimum();
        int hi = v.maximum();
        if (x == lo || x == hi) {
            return; // already in the set
        }
        if (x < lo) {
            t.note(x + " is the new minimum here; the old minimum, " + lo + ", goes down instead");
            v.setMinMax(x, hi);
            x = lo;
        }
        if (v.u > 2) {
            int h = v.high(x);
            Veb cluster = clusterOf(v, h);
            if (cluster.empty()) {
                // The only recursive call that does real work: the cluster's own insert is O(1).
                t.note(x + " goes to cluster " + h + " as " + v.low(x) + ". The cluster is empty: record " + h
                        + " in the summary");
                insert(summaryOf(v), h);
                visit(cluster);
                cluster.setMinMax(v.low(x), v.low(x));
            } else {
                t.note(x + " goes to cluster " + h + " as " + v.low(x));
                insert(cluster, v.low(x));
            }
        }
        if (x > hi) {
            int lowest = v.minimum();
            v.setMinMax(lowest, x);
        }
    }

    /** Cluster h of v, made now if it has never been used. */
    private Veb clusterOf(Veb v, int h) {
        Veb cluster = v.clusters[h];
        if (cluster == null) {
            cluster = new Veb(nodes, v.rootU);
            v.clusters[h] = cluster;
            v.box.setChild("c" + h, cluster.box);
        }
        return cluster;
    }

    private Veb summaryOf(Veb v) {
        if (v.summary == null) {
            v.summary = new Veb(nodes, v.rootU);
            v.box.setChild("summary", v.summary.box);
        }
        return v.summary;
    }

    /** The smallest value in the set that is larger than x, or null. */
    public Integer successor(int x) {
        clearMarks();
        t.note("Successor of " + x);
        Integer found = successor(root, x);
        t.set("successor", found == null ? "none" : found);
        return found;
    }

    private Integer successor(Veb v, int x) {
        visit(v);
        if (v.empty()) {
            return null;
        }
        if (v.u == 2) {
            return x == 0 && v.maximum() == 1 ? Integer.valueOf(1) : null;
        }
        int lo = v.minimum();
        if (x < lo) {
            t.note(x + " is below the minimum here: the answer is the minimum, " + lo);
            return lo;
        }
        int h = v.high(x);
        int l = v.low(x);
        Veb cluster = v.clusters[h];
        if (cluster != null && !cluster.empty()) {
            visit(cluster);
            if (l < cluster.maximum()) {
                // The answer is in x's own cluster: one recursive call, and the summary is not needed.
                t.note(x + " is " + l + " in cluster " + h + ", below the cluster's maximum: look inside the cluster");
                int offset = successor(cluster, l);
                return v.index(h, offset);
            }
        }
        // Otherwise it is the minimum of the next cluster in use, which the summary knows.
        t.note("Nothing after " + x + " in cluster " + h + ": ask the summary for the next cluster in use");
        if (v.summary == null) {
            return null;
        }
        Integer nextCluster = successor(v.summary, h);
        if (nextCluster == null) {
            return null;
        }
        Veb next = v.clusters[nextCluster];
        visit(next);
        t.note("The answer is the minimum of cluster " + nextCluster);
        int lowest = next.minimum();
        return v.index(nextCluster, lowest);
    }

    private void visit(Veb v) {
        if (!marked.contains(v.box)) {
            v.box.mark("active");
            marked.add(v.box);
        }
    }

    private void clearMarks() {
        for (TracedNode box : marked) {
            box.mark("idle");
        }
        marked.clear();
    }

    private static void apply(VanEmdeBoasTree tree, Json operation) {
        String name = operation.get(0).asString();
        switch (name) {
            case "insert" -> tree.insert(operation.get(1).asInt());
            case "successor" -> tree.successor(operation.get(1).asInt());
            default -> throw new IllegalArgumentException("unknown operation: " + name);
        }
    }

    public static void run(Json input, Tracer t) {
        VanEmdeBoasTree tree = new VanEmdeBoasTree(t, input.get("universe").asInt());
        for (Json operation : input.get("operations").asList()) {
            apply(tree, operation);
        }
    }
}
