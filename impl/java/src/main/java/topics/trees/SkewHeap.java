// A skew heap: a self-adjusting min-heap that merges along right spines and always swaps children.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;

/**
 * A min-heap of integers as a heap-ordered binary tree, with no balance information at all.
 *
 * <p>Merge walks down the right spines of the two heaps, as a leftist heap does, but instead of
 * checking which side is shorter it swaps the children of every node on the way. A long right spine
 * can appear, but merging along it swaps it over to the left, so a run of operations costs O(log n)
 * each on average. On screen, each right subtree is cut off while it is merged, so the heaps waiting
 * to be merged stand apart.
 */
public final class SkewHeap {
    private final Tracer t;
    private final TracedNodes nodes;
    private final String name; // labels the numbers shown
    private final String pointer; // labels the tag on the root
    private TracedNode root;
    private int size;

    public SkewHeap(Tracer t, TracedNodes nodes, String name, String pointer) {
        this.t = t;
        this.nodes = nodes;
        this.name = name;
        this.pointer = pointer;
    }

    /** Merge two heaps: the smaller root stays on top, its right subtree merges with the other heap, and the children swap. */
    private TracedNode merge(TracedNode a, TracedNode b) {
        if (a == null) {
            return b;
        }
        if (b == null) {
            return a;
        }
        t.enter("merge", "a", a.peek(), "b", b.peek());
        int aKey = a.value();
        int bKey = b.value();
        if (bKey < aKey) {
            TracedNode smaller = b; // a is the root with the smaller key
            b = a;
            a = smaller;
        }
        TracedNode rest = a.right();
        if (rest != null) {
            a.setRight(null); // cut the right subtree off: it merges with b
        }
        TracedNode merged = merge(rest, b);
        TracedNode left = a.left();
        a.setLeft(merged); // swap the children: the merged heap goes on the left,
        if (left != null) {
            a.setRight(left); // and the old left subtree moves right
        }
        t.exit();
        return a;
    }

    /** A new key is a heap of one node: merge it in. */
    public void insert(int key) {
        TracedNode node = nodes.create(key);
        root = merge(root, node);
        size++;
        show();
    }

    /** Remove the root, the smallest key, and merge its two subtrees. */
    public Integer extractMin() {
        if (root == null) {
            t.note("The heap is empty: nothing to extract");
            return null;
        }
        TracedNode top = root;
        int key = top.peek();
        t.set("extracted", key);
        TracedNode left = top.left();
        TracedNode right = top.right();
        nodes.free(top);
        root = merge(left, right);
        size--;
        show();
        return key;
    }

    /** Take in every key of another heap, with one merge. */
    public void union(SkewHeap other) {
        t.note("Merge the two heaps, " + size + " and " + other.size + " keys, along their right spines");
        nodes.drop(other.pointer);
        root = merge(root, other.root);
        size += other.size;
        other.root = null;
        other.size = 0;
        t.set("size of " + other.name, null);
        t.set("right spine of " + other.name, null);
        show();
    }

    /** Point at the root, and show the size and the length of the right spine. */
    private void show() {
        nodes.pointer(pointer, root);
        int spine = 0;
        for (TracedNode node = root; node != null; node = node.right()) {
            spine++;
        }
        t.set("size of " + name, size);
        t.set("right spine of " + name, spine);
    }

    public static void run(Json input, Tracer t) {
        TracedNodes nodes = t.nodes("heap", "tree");
        boolean two = input.has("second");
        SkewHeap heap = new SkewHeap(t, nodes, two ? "H1" : "H", "root");
        for (Json key : input.get("first").asList()) {
            heap.insert(key.asInt());
        }
        SkewHeap other = new SkewHeap(t, nodes, "H2", "H2");
        if (two) {
            for (Json key : input.get("second").asList()) {
                other.insert(key.asInt());
            }
        }
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            if (name.equals("insert")) {
                heap.insert(operation.get(1).asInt());
            } else if (name.equals("extract_min")) {
                heap.extractMin();
            } else if (name.equals("union") && two) {
                heap.union(other);
            }
        }
    }
}
