// A Cartesian tree: a heap by value whose in-order walk gives back the array, built in O(n) with a stack.
package topics.trees;

import algoviz.Json;
import algoviz.TracedArray;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedStack;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * The Cartesian tree of an array of integers.
 *
 * <p>The root holds the smallest value. The values to its left in the array form its left
 * subtree and those to its right its right subtree, built the same way. So the tree is a
 * min-heap by value and, by position, a search tree: an in-order walk reads the array.
 * Node i stands for position i (nodes are created in order, so a node's id is its position).
 */
public final class CartesianTree {
    private final Tracer t;
    private final TracedArray values;
    private final TracedNodes nodes;
    private final TracedStack stack;
    private final List<TracedNode> at = new ArrayList<>(); // the node for each position
    private final List<TracedNode> marked = new ArrayList<>(); // nodes the last query marked
    private TracedNode root;

    public CartesianTree(Tracer t, int[] values) {
        this.t = t;
        this.values = t.array("values", values);
        nodes = t.nodes("tree", "tree");
        stack = t.stack("stack");
        t.legend("frontier", "On the stack");
        build();
    }

    public TracedNode root() {
        return root;
    }

    /** Add the values from left to right. The stack holds the right spine: the nodes that can still gain a right child. */
    private void build() {
        for (int i = 0; i < values.size(); i++) {
            values.pointer("i", i);
            TracedNode node = nodes.create(values.get(i));
            at.add(node);
            // Every spine node with a larger value belongs below the new node: pop them.
            int last = -1; // the last position popped: the top of the new node's left subtree
            while (!stack.isEmpty() && values.less(i, stack.top())) {
                last = stack.pop();
                at.get(last).mark("done"); // off the spine: its subtree is final
            }
            if (stack.isEmpty()) {
                root = node; // smaller than everything so far
                nodes.pointer("root", node);
            } else {
                at.get(stack.top()).setRight(node);
            }
            if (last >= 0) {
                node.setLeft(at.get(last));
            }
            stack.push(i);
            node.mark("frontier");
        }
        values.pointer("i", -1);
        t.note("Every value is in. The nodes left on the stack are the right spine, from the root down");
        while (!stack.isEmpty()) {
            int position = stack.pop();
            at.get(position).mark("done");
        }
    }

    /** The minimum of values[lo..hi]. It is the first node on the way down from the root whose position lies in the range. */
    public int rangeMin(int lo, int hi) {
        for (TracedNode node : marked) {
            node.mark("done");
        }
        marked.clear();
        values.range("query", lo, hi);
        TracedNode node = root;
        int position = node.id();
        while (position < lo || position > hi) {
            nodes.pointer("cur", node);
            node.mark("rejected");
            marked.add(node);
            node = position < lo ? node.right() : node.left(); // the whole range lies on one side
            position = node.id();
        }
        nodes.pointer("cur", node);
        int smallest = node.value();
        node.mark("path");
        marked.add(node);
        t.set("min", smallest);
        nodes.drop("cur");
        return smallest;
    }

    public static void run(Json input, Tracer t) {
        CartesianTree tree = new CartesianTree(t, input.get("values").asIntArray());
        for (Json query : input.get("queries").asList()) {
            tree.rangeMin(query.get(0).asInt(), query.get(1).asInt());
        }
    }
}
