// Centroid decomposition: remove a node that splits the tree into pieces of at most half its size, and repeat in every piece.
package topics.trees;

import algoviz.Json;
import algoviz.TracedGraph;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Builds the centroid tree of a tree.
 *
 * <p>A centroid of a tree of `total` nodes is a node whose removal leaves no piece of more than
 * total / 2 nodes; every tree has one. Removing it and recursing into each piece gives the
 * centroid tree: its root is the first centroid and the children of a centroid are the centroids
 * of the pieces it left. Every piece is at most half the size of the one before, so the centroid
 * tree is at most log2(n) + 1 levels deep.
 */
public final class CentroidDecomposition {
    private static final int NONE = -1;

    private final Tracer t;
    private final TracedGraph tree;
    private final boolean[] removed;
    private final int[] size;
    private final TracedNodes centroids;
    private final List<Integer> order = new ArrayList<>(); // the centroids in the order they are found

    public CentroidDecomposition(Tracer t, TracedGraph tree) {
        this.t = t;
        this.tree = tree;
        removed = new boolean[tree.size()];
        size = new int[tree.size()];
        centroids = t.nodes("centroid tree", "tree");
        t.legend("done", "Removed centroid");
        t.legend("rejected", "Cut");
    }

    /** The centroids in the order they are found. */
    public List<Integer> order() {
        return order;
    }

    /** The centroid tree of the piece that contains {@code entry}. */
    public TracedNode decompose(int entry) {
        return decompose(entry, null, "");
    }

    private TracedNode decompose(int entry, TracedNode above, String field) {
        int total = sizes(entry, NONE);
        if (total > 1) {
            t.note("A piece of " + total + " nodes: from " + tree.label(entry) + ", step towards any part of more than "
                    + total / 2);
        }
        int centroid = find(entry, total);
        removed[centroid] = true;
        order.add(centroid);
        tree.markNode(centroid, "done");
        TracedNode node = centroids.create(centroid, tree.label(centroid));
        if (above != null) {
            above.setChild(field, node);
        }
        List<Integer> pieces = new ArrayList<>();
        for (int v : tree.neighbors(centroid)) {
            if (!removed[v]) {
                pieces.add(v);
            }
        }
        for (int v : pieces) {
            tree.markEdge(centroid, v, "rejected"); // removing the centroid cuts its edges
        }
        if (!pieces.isEmpty()) {
            t.note("Remove " + tree.label(centroid) + ": " + pieces.size() + (pieces.size() > 1 ? " pieces" : " piece")
                    + " left, none bigger than " + total / 2);
        }
        for (int k = 0; k < pieces.size(); k++) {
            decompose(pieces.get(k), node, String.valueOf(k));
        }
        return node;
    }

    /** The size of u's subtree within its piece, with the piece hung from the node the search began at. */
    private int sizes(int u, int parent) {
        size[u] = 1;
        for (int v : tree.neighbors(u)) {
            if (v != parent && !removed[v]) {
                size[u] += sizes(v, u);
            }
        }
        tree.setValue(u, size[u]);
        return size[u];
    }

    /** Walk from the entry towards a part of more than total / 2 nodes until there is none. */
    private int find(int entry, int total) {
        int u = entry;
        int cameFrom = NONE;
        List<Integer> walked = new ArrayList<>(List.of(u));
        tree.markNode(u, "active");
        while (true) {
            int heavier = NONE;
            for (int v : tree.neighbors(u)) {
                if (heavier == NONE && v != cameFrom && !removed[v] && 2 * size[v] > total) {
                    heavier = v;
                }
            }
            if (heavier == NONE) {
                break; // every part below u is at most half, and so is the part above: total - size[u] < total / 2
            }
            cameFrom = u;
            u = heavier;
            walked.add(u);
            tree.markNode(u, "active");
        }
        for (int k = 0; k + 1 < walked.size(); k++) {
            tree.markNode(walked.get(k), "idle");
        }
        return u;
    }

    public static void run(Json input, Tracer t) {
        TracedGraph tree = t.graph("tree", input.get("tree"));
        CentroidDecomposition decomposition = new CentroidDecomposition(t, tree);
        decomposition.decompose(input.get("start").asInt());
    }
}
