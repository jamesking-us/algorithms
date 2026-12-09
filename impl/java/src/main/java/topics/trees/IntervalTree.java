// An interval tree: a binary search tree of intervals in which every node knows the largest end point below it.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Deque;
import java.util.List;

/**
 * Closed intervals {@code [low, high]} of integers, with queries for the ones that overlap a given interval.
 *
 * <p>The tree is a binary search tree ordered by {@code low} (and by {@code high} among equal lows). Each
 * node also stores {@code max}: the largest {@code high} among the intervals in its subtree. That one
 * number lets a query rule out a whole subtree without looking inside it.
 *
 * <p>Nothing here rebalances the tree: the intervals are expected in an order that keeps it
 * shallow. A real one adds {@code max} to a red-black tree and repairs it in every rotation.
 */
public final class IntervalTree {
    private static final int LOW = 0;  // where a node keeps the two ends of its interval
    private static final int HIGH = 1;

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Integer> maxes = new ArrayList<>();  // the largest end point in each node's subtree, by node id
    private final List<TracedNode> marked = new ArrayList<>();  // nodes still marked by the last query
    private TracedNode root;

    public IntervalTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
    }

    public TracedNode root() {
        return root;
    }

    /** How an interval is written in captions. */
    private static String show(int low, int high) {
        return "[" + low + ", " + high + "]";
    }

    /** Add an interval as a leaf and raise {@code max} on the way back up. False if it was already there. */
    public boolean insert(int low, int high) {
        clearMarks();
        if (root == null) {
            root = create(low, high);
            nodes.pointer("root", root);
            return true;
        }
        // Walk down as in any binary search tree, remembering the path.
        List<TracedNode> path = new ArrayList<>();
        boolean goesLeft = false;
        TracedNode cur = root;
        while (cur != null) {
            nodes.pointer("cur", cur);
            int start = cur.key(LOW);
            int end = cur.peekKey(HIGH);
            if (low == start && high == end) {
                nodes.drop("cur");
                return false;
            }
            path.add(cur);
            goesLeft = low < start || (low == start && high < end);
            cur = goesLeft ? cur.left() : cur.right();
        }
        TracedNode node = create(low, high);
        if (goesLeft) {
            path.get(path.size() - 1).setLeft(node);
        } else {
            path.get(path.size() - 1).setRight(node);
        }
        nodes.drop("cur");

        // Every node on the path has the new interval below it. Once one already reaches as far, so do all above it.
        while (!path.isEmpty() && maxOf(path.get(path.size() - 1)) < high) {
            TracedNode above = path.remove(path.size() - 1);
            maxes.set(above.id(), high);
            above.note("max " + high);
        }
        return true;
    }

    /** One stored interval that overlaps {@code [low, high]}, or null. A single walk down the tree. */
    public TracedNode findOverlap(int low, int high) {
        clearMarks();
        if (root == null) {
            return null;
        }
        t.set("query", show(low, high));
        TracedNode cur = root;
        TracedNode found = null;
        while (cur != null && found == null) {
            nodes.pointer("cur", cur);
            int start = cur.key(LOW);
            int end = cur.key(HIGH);
            if (start <= high && low <= end) {
                found = cur;
            } else if (cur.left() != null && maxOf(cur.left()) >= low) {
                // Something on the left ends at or after `low`. If even that does not overlap, it starts
                // after `high`, and everything on the right starts later still.
                if (cur.right() != null) {
                    t.note("The left subtree reaches " + maxOf(cur.left()) + ", as far as the query: "
                        + "if nothing there overlaps, nothing on the right can, so the right subtree is skipped");
                    reject(cur.right());
                }
                cur = cur.left();
            } else {
                if (cur.left() != null) {
                    t.note("The left subtree reaches only " + maxOf(cur.left()) + ": every interval there ends before "
                        + low + ", so the whole subtree is skipped");
                    reject(cur.left());
                }
                cur = cur.right();
            }
        }
        if (found != null) {
            t.note(show(found.peekKey(LOW), found.peekKey(HIGH)) + " overlaps " + show(low, high));
            accept(found);
        } else {
            t.note("The walk fell off the tree: nothing overlaps " + show(low, high));
        }
        nodes.drop("cur");
        return found;
    }

    /** Every stored interval that overlaps {@code [low, high]}, in increasing order of {@code low}. */
    public List<TracedNode> findAll(int low, int high) {
        clearMarks();
        List<TracedNode> found = new ArrayList<>();
        if (root == null) {
            return found;
        }
        t.set("query", show(low, high));
        collect(root, low, high, found);
        nodes.drop("cur");
        t.set("overlaps", found.size());
        return found;
    }

    /** Add the overlapping intervals of this subtree to {@code found}, in order, skipping what cannot overlap. */
    private void collect(TracedNode node, int low, int high, List<TracedNode> found) {
        if (node == null) {
            return;
        }
        if (maxOf(node) < low) {
            t.note("The subtree under " + show(node.peekKey(LOW), node.peekKey(HIGH)) + " reaches only " + maxOf(node)
                + ": every interval in it ends before " + low + ", so it is skipped");
            reject(node);
            return;
        }
        collect(node.left(), low, high, found);
        nodes.pointer("cur", node);
        int start = node.key(LOW);
        int end = node.key(HIGH);
        if (start <= high && low <= end) {
            accept(node);
            found.add(node);
        }
        if (start <= high) {
            collect(node.right(), low, high, found);
        } else if (node.right() != null) {
            t.note(show(start, end) + " starts after " + high
                + ", and everything to its right starts later still: the right subtree is skipped");
            reject(node.right());
        }
    }

    /** A new leaf holding the two ends of its interval. The largest end point below it is its own. */
    private TracedNode create(int low, int high) {
        maxes.add(high);
        TracedNode node = nodes.createKeys(List.of(low, high));
        node.note("max " + high);
        return node;
    }

    public int maxOf(TracedNode node) {
        return maxes.get(node.id());
    }

    /** Mark a node whose interval is part of the answer. */
    private void accept(TracedNode node) {
        node.mark("path");
        marked.add(node);
    }

    /** Mark the top of a subtree that a query ruled out without entering it. */
    private void reject(TracedNode node) {
        node.mark("rejected");
        marked.add(node);
    }

    /** Remove the marks the last query left. */
    private void clearMarks() {
        for (TracedNode node : marked) {
            node.mark("idle");
        }
        marked.clear();
    }

    /** The intervals in increasing order, each as {@code {low, high}}, untraced. */
    public List<int[]> toList() {
        List<int[]> intervals = new ArrayList<>();
        Deque<TracedNode> stack = new ArrayDeque<>();
        TracedNode node = root;
        while (!stack.isEmpty() || node != null) {
            while (node != null) {
                stack.push(node);
                node = node.left();
            }
            node = stack.pop();
            intervals.add(new int[] {node.peekKey(LOW), node.peekKey(HIGH)});
            node = node.right();
        }
        return intervals;
    }

    public static void run(Json input, Tracer t) {
        IntervalTree tree = new IntervalTree(t);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            int low = operation.get(1).asInt();
            int high = operation.get(2).asInt();
            switch (name) {
                case "insert" -> tree.insert(low, high);
                case "find_overlap" -> tree.findOverlap(low, high);
                case "find_all" -> tree.findAll(low, high);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
