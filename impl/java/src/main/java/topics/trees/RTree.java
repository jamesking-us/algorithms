// An R-tree: rectangles grouped into nodes of bounded size, each node holding the bounding box of its group, so that a search visits only nodes whose box meets the query.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedPlane;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Guttman's R-tree with the quadratic split.
 *
 * <p>A node holds at most `capacity` entries and, unless it is the root, at least `capacity / 2`. A
 * new rectangle goes down to the leaf whose box grows least to take it. A node that overflows is
 * split in two, and the split may climb to the root, which is how the tree grows taller: from the
 * top, so that every leaf stays at the same depth.
 */
public final class RTree {
    /** A rectangle: x_lo, y_lo, x_hi, y_hi. */
    public record Rect(int xLo, int yLo, int xHi, int yHi) {
        int area() {
            return (xHi - xLo) * (yHi - yLo);
        }

        Rect union(Rect b) {
            return new Rect(Math.min(xLo, b.xLo), Math.min(yLo, b.yLo), Math.max(xHi, b.xHi), Math.max(yHi, b.yHi));
        }

        /** How much this box's area grows if it has to cover r as well. */
        int enlargement(Rect r) {
            return union(r).area() - area();
        }

        /** Whether two rectangles share a point; touching edges count. */
        boolean overlaps(Rect b) {
            return xLo <= b.xHi && b.xLo <= xHi && yLo <= b.yHi && b.yLo <= yHi;
        }

        List<double[]> corners() {
            return List.of(new double[] {xLo, yLo}, new double[] {xHi, yLo}, new double[] {xHi, yHi}, new double[] {xLo, yHi});
        }
    }

    /** A node of the R-tree: up to `capacity` entries, rectangles in a leaf and nodes above. */
    private static final class Node {
        final int number;
        final String name;
        final boolean leaf;
        final TracedNode box; // how the node is drawn in the tree
        List<Integer> entries = new ArrayList<>(); // rectangle numbers in a leaf, node numbers above
        Node parent;
        Rect mbr = new Rect(0, 0, 0, 0); // the bounding box of the entries

        Node(int number, boolean leaf, TracedNode box) {
            this.number = number;
            this.name = "N" + (number + 1);
            this.leaf = leaf;
            this.box = box;
        }
    }

    private final Tracer t;
    private final TracedPlane plane;
    private final int capacity;
    private final int minimum;
    private final TracedNodes tree;
    private final List<Rect> rects = new ArrayList<>();
    private final List<TracedNode> items = new ArrayList<>(); // each rectangle's box in the tree
    private final List<Integer> points = new ArrayList<>(); // each rectangle's label in the plane
    private final List<Node> nodes = new ArrayList<>();
    private Node root;
    private final List<TracedNode> marked = new ArrayList<>(); // boxes the last operation marked
    private List<Integer> found = new ArrayList<>(); // rectangles the last search found
    private final List<Node> skipped = new ArrayList<>(); // nodes the last search skipped

    public RTree(Tracer t, TracedPlane plane, int capacity) {
        this.t = t;
        this.plane = plane;
        this.capacity = capacity;
        minimum = capacity / 2;
        tree = t.nodes("tree", "tree");
        root = newNode(true);
        tree.pointer("root", root.box);
        t.legend("frontier", "Node box");
    }

    private static String rectName(int i) {
        return "R" + (i + 1);
    }

    private Node newNode(boolean leaf) {
        int number = nodes.size();
        Node node = new Node(number, leaf, tree.create(number, "N" + (number + 1)));
        nodes.add(node);
        return node;
    }

    private Rect entryRect(Node node, int entry) {
        return node.leaf ? rects.get(entry) : nodes.get(entry).mbr;
    }

    private TracedNode entryBox(Node node, int entry) {
        return node.leaf ? items.get(entry) : nodes.get(entry).box;
    }

    private String entryName(Node node, int entry) {
        return node.leaf ? rectName(entry) : nodes.get(entry).name;
    }

    // -- insertion -------------------------------------------------------------------

    public void insert(Rect r) {
        clearMarks();
        int i = rects.size();
        rects.add(r);
        plane.path(rectName(i), r.corners(), true, null);
        points.add(plane.add((r.xLo() + r.xHi()) / 2.0, (r.yLo() + r.yHi()) / 2.0, rectName(i), "dot"));
        items.add(tree.create(i, rectName(i)));
        Node leaf = chooseLeaf(r);
        leaf.entries.add(i);
        show(leaf);
        Node sibling = leaf.entries.size() > capacity ? split(leaf) : null;
        adjust(leaf, sibling);
    }

    /** From the root down, take the child whose box grows least; on a tie the smaller box, then the first. */
    private Node chooseLeaf(Rect r) {
        Node node = root;
        mark(node.box, "active");
        while (!node.leaf) {
            int best = -1;
            int bestGrowth = 0;
            int bestArea = 0;
            List<String> growths = new ArrayList<>();
            for (int child : node.entries) {
                Rect mbr = nodes.get(child).mbr;
                int growth = mbr.enlargement(r);
                growths.add(nodes.get(child).name + " +" + growth);
                if (best < 0 || growth < bestGrowth || (growth == bestGrowth && mbr.area() < bestArea)) {
                    best = child;
                    bestGrowth = growth;
                    bestArea = mbr.area();
                }
            }
            t.note("Choose a child of " + node.name + " by growth in area: " + String.join(", ", growths));
            node = nodes.get(best);
            mark(node.box, "active");
        }
        return node;
    }

    /** Quadratic split: the two entries that would waste the most space together start two groups. */
    private Node split(Node node) {
        List<Integer> entries = node.entries;
        int seedA = -1;
        int seedB = -1;
        int worst = 0;
        for (int a = 0; a < entries.size(); a++) {
            for (int b = a + 1; b < entries.size(); b++) {
                Rect ra = entryRect(node, entries.get(a));
                Rect rb = entryRect(node, entries.get(b));
                int waste = ra.union(rb).area() - ra.area() - rb.area();
                if (seedA < 0 || waste > worst) {
                    seedA = a;
                    seedB = b;
                    worst = waste;
                }
            }
        }
        t.note(node.name + " has " + entries.size() + " entries, one too many: split it. "
                + entryName(node, entries.get(seedA)) + " and " + entryName(node, entries.get(seedB))
                + " would waste the most area in one box (" + worst + "): they start the two groups");
        List<Integer> groupA = new ArrayList<>(List.of(entries.get(seedA)));
        List<Integer> groupB = new ArrayList<>(List.of(entries.get(seedB)));
        Rect boxA = entryRect(node, entries.get(seedA));
        Rect boxB = entryRect(node, entries.get(seedB));
        List<Integer> rest = new ArrayList<>();
        for (int k = 0; k < entries.size(); k++) {
            if (k != seedA && k != seedB) {
                rest.add(entries.get(k));
            }
        }
        while (!rest.isEmpty()) {
            // A group that needs every remaining entry to reach the minimum takes them all.
            if (groupA.size() + rest.size() == minimum) {
                for (int e : rest) {
                    groupA.add(e);
                    boxA = boxA.union(entryRect(node, e));
                }
                break;
            }
            if (groupB.size() + rest.size() == minimum) {
                for (int e : rest) {
                    groupB.add(e);
                    boxB = boxB.union(entryRect(node, e));
                }
                break;
            }
            // Next, the entry that cares most which group it joins.
            int pick = 0;
            int bestGap = -1;
            for (int k = 0; k < rest.size(); k++) {
                Rect candidate = entryRect(node, rest.get(k));
                int gap = Math.abs(boxA.enlargement(candidate) - boxB.enlargement(candidate));
                if (gap > bestGap) {
                    pick = k;
                    bestGap = gap;
                }
            }
            int chosen = rest.remove(pick);
            Rect r = entryRect(node, chosen);
            int growA = boxA.enlargement(r);
            int growB = boxB.enlargement(r);
            boolean toA;
            if (growA != growB) {
                toA = growA < growB; // the group whose box grows less
            } else if (boxA.area() != boxB.area()) {
                toA = boxA.area() < boxB.area(); // then the smaller box
            } else {
                toA = groupA.size() <= groupB.size(); // then the smaller group
            }
            if (toA) {
                groupA.add(chosen);
                boxA = boxA.union(r);
            } else {
                groupB.add(chosen);
                boxB = boxB.union(r);
            }
        }
        Node sibling = newNode(node.leaf);
        node.entries = groupA;
        sibling.entries = groupB;
        show(node);
        show(sibling);
        return sibling;
    }

    /** Walk back up: each parent's box grows to cover its children, and takes in the sibling of a split. */
    private void adjust(Node node, Node sibling) {
        while (node != root) {
            Node parent = node.parent;
            if (sibling != null) {
                parent.entries.add(sibling.number);
            }
            show(parent);
            sibling = parent.entries.size() > capacity ? split(parent) : null;
            node = parent;
        }
        if (sibling != null) {
            // The root split: a new root above the two halves makes the tree one level taller.
            t.note("The root split: a new root holds the two halves, and every leaf is one level deeper");
            Node newRoot = newNode(false);
            newRoot.entries = new ArrayList<>(List.of(node.number, sibling.number));
            root = newRoot;
            show(newRoot);
            tree.pointer("root", newRoot.box);
        }
    }

    /** Recompute a node's box from its entries and redraw it, in the plane and in the tree. */
    private void show(Node node) {
        Rect box = entryRect(node, node.entries.get(0));
        for (int k = 1; k < node.entries.size(); k++) {
            box = box.union(entryRect(node, node.entries.get(k)));
        }
        node.mbr = box;
        if (!node.leaf) {
            for (int e : node.entries) {
                nodes.get(e).parent = node;
            }
        }
        plane.path(node.name, box.corners(), true, "frontier");
        List<TracedNode> children = new ArrayList<>();
        for (int e : node.entries) {
            children.add(entryBox(node, e));
        }
        node.box.setChildren(children);
    }

    // -- search ----------------------------------------------------------------------

    /** Every rectangle that meets q: only nodes whose box meets q are opened. */
    public List<Integer> search(Rect q) {
        clearMarks();
        t.note("Search: open only the nodes whose box meets the query");
        plane.path("query", q.corners(), true, "target");
        List<Integer> result = new ArrayList<>();
        mark(root.box, "active");
        search(root, q, result);
        found = result;
        t.set("found", result.size());
        return result;
    }

    private void search(Node node, Rect q, List<Integer> result) {
        for (int e : node.entries) {
            Rect r = entryRect(node, e);
            if (!r.overlaps(q)) {
                mark(entryBox(node, e), "rejected"); // nothing inside this box can meet q
                if (node.leaf) {
                    plane.mark(points.get(e), "rejected");
                } else {
                    skipped.add(nodes.get(e));
                    plane.path(nodes.get(e).name, r.corners(), true, "rejected");
                }
            } else if (node.leaf) {
                mark(items.get(e), "path");
                plane.mark(points.get(e), "path");
                plane.path(rectName(e), r.corners(), true, "path");
                result.add(e);
            } else {
                mark(nodes.get(e).box, "active");
                search(nodes.get(e), q, result);
            }
        }
    }

    private void mark(TracedNode box, String state) {
        box.mark(state);
        marked.add(box);
    }

    /** Undo what the last operation marked, in the tree and in the plane. */
    private void clearMarks() {
        for (TracedNode box : marked) {
            box.mark("idle");
        }
        marked.clear();
        if (!found.isEmpty() || !skipped.isEmpty()) {
            plane.markAll(points, "idle");
        }
        for (int e : found) {
            plane.path(rectName(e), rects.get(e).corners(), true, null);
        }
        for (Node node : skipped) {
            plane.path(node.name, node.mbr.corners(), true, "frontier");
        }
        found = new ArrayList<>();
        skipped.clear();
    }

    private static Rect rect(Json r) {
        return new Rect(r.get(0).asInt(), r.get(1).asInt(), r.get(2).asInt(), r.get(3).asInt());
    }

    public static void run(Json input, Tracer t) {
        TracedPlane plane = t.plane("plane", input.get("plane"));
        RTree tree = new RTree(t, plane, input.get("capacity").asInt());
        for (Json r : input.get("rectangles").asList()) {
            tree.insert(rect(r));
        }
        for (Json q : input.get("searches").asList()) {
            tree.search(rect(q));
        }
    }
}
