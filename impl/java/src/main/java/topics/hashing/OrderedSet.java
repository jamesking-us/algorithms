// An ordered set: a set that keeps its keys in order, so it can answer "what is the nearest key?".
package topics.hashing;

import algoviz.Json;
import algoviz.TracedList;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A set of integers kept in a binary search tree.
 *
 * <p>A hash set can only say whether a key is present. This one can also find the smallest
 * and largest keys, the nearest key on either side of a value, and every key in a range.
 */
public final class OrderedSet {
    private final Tracer t;
    private final TracedNodes nodes;
    private TracedNode root;
    private int count;
    private final List<TracedNode> shown = new ArrayList<>(); // nodes marked by the last range query
    private boolean bestShown;

    public OrderedSet(Tracer t) {
        this.t = t;
        this.nodes = t.nodes("tree", "tree");
    }

    public int size() {
        return count;
    }

    /** Take down what the previous query left on screen. */
    private void tidy() {
        if (bestShown) {
            nodes.drop("best");
            bestShown = false;
        }
        for (TracedNode node : shown) {
            node.mark("idle");
        }
        shown.clear();
    }

    /** Add a key. Returns false if it was already there. */
    public boolean add(int key) {
        tidy();
        if (root == null) {
            root = nodes.create(key);
            nodes.pointer("root", root);
            count++;
            return true;
        }
        TracedNode cur = root;
        while (true) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                nodes.drop("cur");
                return false;
            }
            if (key < here) {
                if (cur.left() == null) {
                    cur.setLeft(nodes.create(key));
                    break;
                }
                cur = cur.left();
            } else {
                if (cur.right() == null) {
                    cur.setRight(nodes.create(key));
                    break;
                }
                cur = cur.right();
            }
        }
        nodes.drop("cur");
        count++;
        return true;
    }

    public boolean contains(int key) {
        tidy();
        TracedNode cur = root;
        boolean found = false;
        while (cur != null && !found) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (key == here) {
                found = true;
            } else if (key < here) {
                cur = cur.left();
            } else {
                cur = cur.right();
            }
        }
        if (root != null) {
            nodes.drop("cur");
        }
        return found;
    }

    /** The smallest key: keep going left. Null if the set is empty. */
    public Integer first() {
        tidy();
        if (root == null) {
            return null;
        }
        TracedNode cur = root;
        nodes.pointer("cur", cur);
        while (cur.left() != null) {
            cur = cur.left();
            nodes.pointer("cur", cur);
        }
        int key = cur.value();
        nodes.drop("cur");
        return key;
    }

    /** The largest key: keep going right. Null if the set is empty. */
    public Integer last() {
        tidy();
        if (root == null) {
            return null;
        }
        TracedNode cur = root;
        nodes.pointer("cur", cur);
        while (cur.right() != null) {
            cur = cur.right();
            nodes.pointer("cur", cur);
        }
        int key = cur.value();
        nodes.drop("cur");
        return key;
    }

    /** The largest key that is x or smaller, or null if every key is larger. */
    public Integer floor(int x) {
        tidy();
        TracedNode best = null;
        TracedNode cur = root;
        while (cur != null) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (here > x) {
                cur = cur.left(); // too large, and so is everything to its right
            } else {
                // Small enough. Anything better is larger than this key, so it is to the right.
                best = cur;
                nodes.pointer("best", best);
                bestShown = true;
                if (here == x) {
                    break;
                }
                cur = cur.right();
            }
        }
        if (root != null) {
            nodes.drop("cur");
        }
        return best == null ? null : best.peek();
    }

    /** The smallest key that is x or larger, or null if every key is smaller. */
    public Integer ceiling(int x) {
        tidy();
        TracedNode best = null;
        TracedNode cur = root;
        while (cur != null) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            if (here < x) {
                cur = cur.right(); // too small, and so is everything to its left
            } else {
                // Large enough. Anything better is smaller than this key, so it is to the left.
                best = cur;
                nodes.pointer("best", best);
                bestShown = true;
                if (here == x) {
                    break;
                }
                cur = cur.left();
            }
        }
        if (root != null) {
            nodes.drop("cur");
        }
        return best == null ? null : best.peek();
    }

    /** Append every key from low to high, in increasing order, to the output. */
    public void range(int low, int high, TracedList out) {
        tidy();
        collect(root, low, high, out);
    }

    private void collect(TracedNode node, int low, int high, TracedList out) {
        if (node == null) {
            return;
        }
        t.enter("collect", "node", node.peek());
        int here = node.value();
        if (low < here) {
            collect(node.left(), low, high, out); // the left subtree may hold keys in the range
        }
        if (low <= here && here <= high) {
            out.append(here);
            node.mark("path");
            shown.add(node);
        }
        if (here < high) {
            collect(node.right(), low, high, out); // and so may the right
        }
        t.exit();
    }

    public static void run(Json input, Tracer t) {
        OrderedSet keys = new OrderedSet(t);
        TracedList result = null;
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            switch (name) {
                case "add" -> keys.add(operation.get(1).asInt());
                case "contains" -> keys.contains(operation.get(1).asInt());
                case "first" -> {
                    Integer key = keys.first();
                    t.note(key == null ? "The set is empty" : "The smallest key is " + key);
                }
                case "last" -> {
                    Integer key = keys.last();
                    t.note(key == null ? "The set is empty" : "The largest key is " + key);
                }
                case "floor" -> {
                    int x = operation.get(1).asInt();
                    Integer key = keys.floor(x);
                    t.note(key == null
                            ? "No key is " + x + " or smaller"
                            : "The largest key that is " + x + " or smaller is " + key);
                }
                case "ceiling" -> {
                    int x = operation.get(1).asInt();
                    Integer key = keys.ceiling(x);
                    t.note(key == null
                            ? "No key is " + x + " or larger"
                            : "The smallest key that is " + x + " or larger is " + key);
                }
                case "range" -> {
                    if (result == null) {
                        result = t.list("result");
                    }
                    keys.range(operation.get(1).asInt(), operation.get(2).asInt(), result);
                }
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
