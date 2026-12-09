// A Fibonacci heap: a lazy min-heap that tidies up only when the minimum is taken out.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/**
 * A min-heap of distinct integers as a list of heap-ordered trees, the root list.
 *
 * <p>Insert only adds a one-node tree to the root list. Extract-min does the postponed work: it
 * consolidates the roots until no two have the same degree. Decrease-key cuts a node that has become
 * smaller than its parent and makes it a root; a parent that loses a second child is cut as well,
 * which keeps every tree bushy. A node that has lost one child is marked, and drawn black.
 */
public final class FibonacciHeap {
    private final Tracer t;
    private final TracedNodes nodes;
    private final TracedNode head;
    private final List<TracedNode> roots = new ArrayList<>();
    private TracedNode min;
    private final Map<Integer, TracedNode> parent = new HashMap<>(); // by node number
    private final Map<Integer, Boolean> marked = new HashMap<>();
    private final Map<Integer, TracedNode> byKey = new HashMap<>(); // to find the node an operation names
    private int size;

    public FibonacciHeap(Tracer t, TracedNodes nodes) {
        this.t = t;
        this.nodes = nodes;
        this.head = nodes.create(0, "H");
    }

    private void showSize() {
        t.set("size", size);
        t.set("roots", roots.size());
    }

    /** Add a one-node tree to the root list, and nothing more. */
    public void insert(int key) {
        TracedNode x = nodes.create(key);
        parent.put(x.id(), null);
        marked.put(x.id(), false);
        byKey.put(key, x);
        roots.add(x);
        head.setChildren(roots);
        if (min == null) {
            setMin(x);
        } else {
            int xKey = x.value();
            int minKey = min.value();
            if (xKey < minKey) {
                setMin(x);
            }
        }
        size++;
        showSize();
    }

    private void setMin(TracedNode x) {
        min = x;
        nodes.pointer("min", x);
    }

    /** Take out the minimum root, make its children roots, then consolidate. */
    public Integer extractMin() {
        TracedNode z = min;
        if (z == null) {
            t.note("The heap is empty: nothing to extract");
            return null;
        }
        int key = z.peek();
        t.set("extracted", key);
        byKey.remove(key);
        List<TracedNode> children = z.children();
        z.setChildren(List.of());
        for (TracedNode child : children) {
            parent.put(child.id(), null);
            unmark(child);
        }
        int at = roots.indexOf(z);
        roots.remove(at);
        roots.addAll(at, children);
        head.setChildren(roots);
        nodes.free(z);
        size--;
        if (!roots.isEmpty()) {
            consolidate();
        } else {
            setMin(null);
        }
        showSize();
        return key;
    }

    /** Link roots of equal degree until every degree occurs once. A[d] is the root of degree d seen so far. */
    private void consolidate() {
        t.note("Consolidate: link roots of the same degree until no two are left");
        List<TracedNode> table = new ArrayList<>();
        for (TracedNode w : new ArrayList<>(roots)) {
            nodes.pointer("w", w);
            TracedNode x = w;
            int d = x.childCount();
            while (d < table.size() && table.get(d) != null) {
                TracedNode y = table.get(d);
                int xKey = x.value();
                int yKey = y.value();
                if (yKey < xKey) {
                    TracedNode swap = x;
                    x = y;
                    y = swap;
                }
                link(y, x);
                table.set(d, null);
                nodes.drop("A[" + d + "]");
                d++;
            }
            while (table.size() <= d) {
                table.add(null);
            }
            table.set(d, x);
            nodes.pointer("A[" + d + "]", x);
        }
        nodes.drop("w");
        for (int d = 0; d < table.size(); d++) {
            if (table.get(d) != null) {
                nodes.drop("A[" + d + "]");
            }
        }
        // The new minimum is one of the few roots left.
        TracedNode best = roots.get(0);
        int bestKey = best.value();
        for (TracedNode root : roots.subList(1, roots.size())) {
            int key = root.value();
            if (key < bestKey) {
                best = root;
                bestKey = key;
            }
        }
        setMin(best);
    }

    /** Root y, with the larger key, becomes the last child of root x. */
    private void link(TracedNode y, TracedNode x) {
        roots.remove(y);
        List<TracedNode> children = new ArrayList<>(x.children());
        children.add(y);
        x.setChildren(children);
        head.setChildren(roots);
        parent.put(y.id(), x);
        unmark(y);
    }

    /** Lower a key. If it is now smaller than its parent's, cut it off and make it a root. */
    public void decreaseKey(int key, int smaller) {
        TracedNode x = byKey.remove(key);
        byKey.put(smaller, x);
        x.setValue(smaller);
        TracedNode p = parent.get(x.id());
        if (p != null) {
            int parentKey = p.value();
            if (smaller < parentKey) {
                t.note(smaller + " is now smaller than its parent " + parentKey + ": cut it off");
                cut(x, p);
                cascadingCut(p);
            } else {
                t.note(smaller + " is not smaller than its parent " + parentKey + ": the order holds, nothing moves");
            }
        }
        int minKey = min.value();
        if (smaller < minKey) {
            setMin(x);
        }
        showSize();
    }

    /** Move x, with its subtree, from under p to the root list. */
    private void cut(TracedNode x, TracedNode p) {
        List<TracedNode> rest = new ArrayList<>();
        for (TracedNode child : p.children()) {
            if (child != x) {
                rest.add(child);
            }
        }
        p.setChildren(rest);
        roots.add(x);
        head.setChildren(roots);
        parent.put(x.id(), null);
        unmark(x);
    }

    /** y has just lost a child. The first time, mark it; the second time, cut it too and go up. */
    private void cascadingCut(TracedNode y) {
        TracedNode z = parent.get(y.id());
        if (z == null) {
            return; // a root may lose any number of children
        }
        if (!marked.get(y.id())) {
            marked.put(y.id(), true);
            y.colour("black");
            t.note(y.peek() + " has lost a child: mark it");
        } else {
            t.note(y.peek() + " was marked and has lost a second child: cut it too");
            cut(y, z);
            cascadingCut(z);
        }
    }

    private void unmark(TracedNode x) {
        if (marked.get(x.id())) {
            marked.put(x.id(), false);
            x.colour("");
        }
    }

    public static void run(Json input, Tracer t) {
        TracedNodes nodes = t.nodes("heap", "tree");
        FibonacciHeap heap = new FibonacciHeap(t, nodes);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            if (name.equals("insert")) {
                heap.insert(operation.get(1).asInt());
            } else if (name.equals("extract_min")) {
                heap.extractMin();
            } else if (name.equals("decrease")) {
                heap.decreaseKey(operation.get(1).asInt(), operation.get(2).asInt());
            }
        }
    }
}
