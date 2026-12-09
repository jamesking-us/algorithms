// A leftist heap: a min-heap as a binary tree whose right spine is kept short, so that two heaps merge quickly.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A min-heap of integers as a heap-ordered binary tree that leans to the left.
 *
 * <p>The null path length of a node, npl, is the number of links on the shortest path from it down
 * to an empty place: 0 for a node with an empty side, and -1 for the empty tree itself. In a leftist
 * heap no node's left child has a smaller npl than its right child. So the right spine is a shortest
 * way down, and it has at most log2(n + 1) nodes. Every operation is a merge, and a merge walks down
 * the two right spines only. On screen, each right subtree is cut off while it is merged, so the heaps
 * waiting to be merged stand apart.
 */
public final class LeftistHeap {
    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Integer> npl; // by node number, shared by heaps that may merge
    private final String name; // labels the numbers shown
    private final String pointer; // labels the tag on the root
    private TracedNode root;
    private int size;

    public LeftistHeap(Tracer t, TracedNodes nodes, List<Integer> npl, String name, String pointer) {
        this.t = t;
        this.nodes = nodes;
        this.npl = npl;
        this.name = name;
        this.pointer = pointer;
    }

    private int nullPathLength(TracedNode node) {
        return node == null ? -1 : npl.get(node.id());
    }

    /** Merge two heaps: the smaller root stays on top and its right subtree merges with the other heap. */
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
            a.setRight(null); // cut the right subtree off: it merges with b, and the result hangs here
        }
        TracedNode merged = merge(rest, b);
        if (nullPathLength(a.left()) < nullPathLength(merged)) {
            t.note("Under " + a.peek()
                    + " the merged heap has the larger npl: it goes on the left, and the left child moves right");
            TracedNode left = a.left();
            a.setLeft(merged);
            if (left != null) {
                a.setRight(left);
            }
        } else {
            a.setRight(merged);
        }
        int length = nullPathLength(a.right()) + 1;
        if (length != npl.get(a.id())) {
            npl.set(a.id(), length);
            a.note("npl=" + length);
        }
        t.exit();
        return a;
    }

    /** A new key is a heap of one node: merge it in. */
    public void insert(int key) {
        TracedNode node = nodes.create(key);
        npl.add(0);
        node.note("npl=0");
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
    public void union(LeftistHeap other) {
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
        List<Integer> npl = new ArrayList<>();
        LeftistHeap heap = new LeftistHeap(t, nodes, npl, two ? "H1" : "H", "root");
        for (Json key : input.get("first").asList()) {
            heap.insert(key.asInt());
        }
        LeftistHeap other = new LeftistHeap(t, nodes, npl, "H2", "H2");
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
