// A binomial heap: a min-heap kept as a list of binomial trees, merged the way binary numbers are added.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/**
 * A min-heap of integers as a forest of binomial trees, at most one of each degree.
 *
 * <p>The binomial tree B0 is one node; Bk is two copies of B(k-1), the root of one made the first
 * child of the root of the other. So Bk has 2^k nodes and its root has k children. A heap of n
 * values has a tree Bk exactly when bit k of n is 1. Every tree is heap-ordered: a parent is never
 * larger than its children. The roots hang under the heap's head, in increasing degree, and each is
 * labelled with its tree's name.
 */
public final class BinomialHeap {
    private final Tracer t;
    private final TracedNodes nodes;
    private final String label;
    private final TracedNode head;
    private List<TracedNode> roots = new ArrayList<>();
    private int size;

    public BinomialHeap(Tracer t, TracedNodes nodes, String label) {
        this.t = t;
        this.nodes = nodes;
        this.label = label;
        this.head = nodes.create(0, label);
    }

    /** The number written in base 2. */
    public static String binary(int n) {
        String digits = "";
        while (n > 0) {
            digits = (n % 2) + digits;
            n /= 2;
        }
        return digits.isEmpty() ? "0" : digits;
    }

    public void showSize() {
        t.set("size of " + label, size);
        t.set("in binary", binary(size));
    }

    /** A new value is a heap of one node, B0: add it as binary numbers are added, carrying. */
    public void insert(int key) {
        TracedNode node = nodes.create(key);
        node.note("B0");
        union(List.of(node), null);
        size++;
        showSize();
    }

    /** The root with the smallest key: the minimum is always a root. */
    public TracedNode minimum() {
        TracedNode best = null;
        int bestKey = 0;
        for (TracedNode root : roots) {
            int key = root.value();
            if (best == null || key < bestKey) {
                best = root;
                bestKey = key;
                nodes.pointer("min", best);
            }
        }
        return best;
    }

    /** Remove the smallest root. Its children, youngest first, form a heap of their own: add it back. */
    public Integer extractMin() {
        if (roots.isEmpty()) {
            t.note("The heap is empty: nothing to extract");
            return null;
        }
        TracedNode best = minimum();
        int key = best.peek();
        t.set("extracted", key);
        roots.remove(best);
        head.setChildren(roots);
        // The children of a Bk root are B(k-1), ..., B0: reversed, they are a heap in increasing degree.
        List<TracedNode> children = new ArrayList<>(best.children());
        Collections.reverse(children);
        TracedNode rest = nodes.create(0, "H'");
        best.setChildren(List.of());
        rest.setChildren(children);
        for (int k = 0; k < children.size(); k++) {
            children.get(k).note("B" + k);
        }
        nodes.free(best);
        size--;
        union(children, rest);
        showSize();
        return key;
    }

    /** Take in the trees of another heap: merge the two root lists by degree, then link equal pairs. */
    public void union(List<TracedNode> others, TracedNode otherHead) {
        List<TracedNode> merged = new ArrayList<>();
        int i = 0;
        int j = 0;
        while (i < roots.size() || j < others.size()) {
            if (j == others.size() || (i < roots.size() && roots.get(i).childCount() <= others.get(j).childCount())) {
                merged.add(roots.get(i++));
            } else {
                merged.add(others.get(j++));
            }
        }
        roots = merged;
        head.setChildren(roots);
        if (otherHead != null) {
            nodes.free(otherHead);
        }

        // Now each degree occurs at most twice, or three times when a carry arrives. Walk the list,
        // and wherever two neighbours have the same degree, link them into one tree of the next
        // degree: that tree is the carry.
        i = 0;
        while (i + 1 < roots.size()) {
            TracedNode x = roots.get(i);
            TracedNode after = roots.get(i + 1);
            nodes.pointer("x", x);
            int degree = x.childCount();
            if (degree != after.childCount()) {
                i++; // a single tree of this degree: the bit is 1, no carry
            } else if (i + 2 < roots.size() && roots.get(i + 2).childCount() == degree) {
                i++; // three of this degree: keep the first, link the other two
            } else {
                int xKey = x.value();
                int afterKey = after.value();
                if (xKey <= afterKey) {
                    link(after, x);
                    roots.remove(i + 1);
                } else {
                    link(x, after);
                    roots.remove(i);
                }
                head.setChildren(roots);
            }
        }
        nodes.drop("x");
    }

    /** Two trees Bk become one B(k+1): the root with the larger key becomes the first child of the other. */
    private void link(TracedNode child, TracedNode root) {
        int degree = root.childCount();
        t.note("Two B" + degree + " trees: link them into one B" + (degree + 1) + ", with the smaller key on top");
        List<TracedNode> children = new ArrayList<>(List.of(child));
        children.addAll(root.children());
        root.setChildren(children);
        child.note("");
        root.note("B" + root.childCount());
    }

    public static void run(Json input, Tracer t) {
        TracedNodes nodes = t.nodes("heap", "tree");
        boolean two = input.has("second");
        BinomialHeap heap = new BinomialHeap(t, nodes, two ? "H1" : "H");
        for (Json key : input.get("first").asList()) {
            heap.insert(key.asInt());
        }
        BinomialHeap other = null;
        if (two) {
            other = new BinomialHeap(t, nodes, "H2");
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
            } else if (name.equals("union") && other != null) {
                t.note("Union: " + other.size + " values join " + heap.size + ", as " + binary(other.size) + " + "
                        + binary(heap.size) + " in binary");
                heap.union(other.roots, other.head);
                heap.size += other.size;
                heap.showSize();
            }
        }
    }
}
