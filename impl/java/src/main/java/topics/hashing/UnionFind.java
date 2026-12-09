// Disjoint sets (union-find): a forest in which each tree is one set, named by its root.
package topics.hashing;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;

public final class UnionFind {
    private final Tracer t;
    private final TracedNodes nodes;
    private final boolean bySize;
    private final boolean compress;
    private final TracedNode[] elements;
    private final int[] sizes;  // elements in the tree under each root; stale for other nodes

    /** Elements 0..count-1, each alone in its own set. The flags switch the optimisations. */
    public UnionFind(Tracer t, int count, boolean bySize, boolean compress) {
        this.t = t;
        nodes = t.nodes("sets", "tree");
        this.bySize = bySize;
        this.compress = compress;
        elements = new TracedNode[count];
        sizes = new int[count];
        for (int x = 0; x < count; x++) {
            elements[x] = nodes.create(x);
            sizes[x] = 1;
        }
    }

    /** The root of the tree that holds x. Two elements are in one set if their roots match. */
    public int find(int x) {
        TracedNode cur = elements[x];
        nodes.pointer("cur", cur);
        while (cur.parent() != null) {
            cur = cur.parent();
            nodes.pointer("cur", cur);
        }
        TracedNode root = cur;
        if (compress) {
            // Path compression: point every node that was passed straight at the root.
            TracedNode node = elements[x];
            while (node != root && node.parent() != root) {
                TracedNode above = node.parent();
                node.setParent(root);
                node = above;
            }
        }
        nodes.drop("cur");
        return root.peek();
    }

    /** Merge the sets that hold a and b. Returns false if they were already one set. */
    public boolean union(int a, int b) {
        int rootA = find(a);
        int rootB = find(b);
        if (rootA == rootB) {
            t.note(a + " and " + b + " have the same root: they are already in one set");
            return false;
        }
        int small = rootA;  // without union by size, a's tree always goes under b's
        int large = rootB;
        if (bySize) {
            if (sizes[rootA] > sizes[rootB]) {
                small = rootB;
                large = rootA;
            }
            t.note("Union by size: root " + small + " (size " + sizes[small] + ") goes under root " + large
                    + " (size " + sizes[large] + ")");
        }
        elements[small].setParent(elements[large]);
        sizes[large] += sizes[small];
        return true;
    }

    /** Each element's parent, or -1 for a root, untraced. */
    public int[] parents() {
        int[] result = new int[elements.length];
        for (int x = 0; x < elements.length; x++) {
            TracedNode parent = elements[x].parent();
            result[x] = parent == null ? -1 : parent.peek();
        }
        return result;
    }

    /** The number of elements in the tree under a root, untraced. */
    public int sizeOf(int root) {
        return sizes[root];
    }

    public static void run(Json input, Tracer t) {
        UnionFind sets = new UnionFind(
                t,
                input.get("size").asInt(),
                input.get("union_by_size").asBoolean(),
                input.get("path_compression").asBoolean());
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int a = operation.get(1).asInt();
            switch (name) {
                case "union" -> {
                    int b = operation.get(2).asInt();
                    t.note("Union " + a + " and " + b);
                    sets.union(a, b);
                }
                case "find" -> {
                    t.note("Find " + a);
                    sets.find(a);
                }
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
