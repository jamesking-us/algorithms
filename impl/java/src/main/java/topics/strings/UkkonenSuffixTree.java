// Ukkonen's algorithm: build the suffix tree of a text online, one character at a time, in O(n).
package topics.strings;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

public final class UkkonenSuffixTree {
    private UkkonenSuffixTree() {}

    public static final int ROOT = 0;

    /**
     * A compressed trie of every suffix of the text. Each link carries a piece of the text, kept
     * as two positions: {@code start}, and {@code stop} for an internal node or the global end for a leaf.
     *
     * <p>The active point (node, edge, length) is where the next suffix to be added ends: {@code length}
     * characters down the link out of {@code node} that begins with the character at position {@code edge}.
     * {@code remainder} counts the suffixes still waiting to be added.
     */
    public static final class SuffixTree {
        private final TracedText text;
        private final String s;
        private final Tracer t;
        final TracedNodes tree;
        private final List<Integer> start = new ArrayList<>();
        private final List<Integer> stop = new ArrayList<>(); // the last position of an internal node's link; unused for a leaf
        private final List<Boolean> isLeaf = new ArrayList<>();
        private final List<Integer> link = new ArrayList<>(); // the suffix link of an internal node
        private final List<Integer> parent = new ArrayList<>();
        private final List<Map<Character, Integer>> children = new ArrayList<>(); // by first character of the link
        private final List<String> drawn = new ArrayList<>(); // the label the link from the parent is drawn with
        final List<TracedNode> visual = new ArrayList<>();
        private final List<String> names = new ArrayList<>();
        final List<Integer> leaves = new ArrayList<>(); // in the order made
        private int end = -1; // the global end: every leaf's link runs to here
        private int internal = 0; // internal nodes made so far, named A, B, C...
        private int activeNode = ROOT;
        private int activeEdge = 0;
        private int activeLength = 0;
        private int remainder = 0;

        public SuffixTree(TracedText text, Tracer t) {
            this.text = text;
            this.s = text.toString();
            this.t = t;
            this.tree = t.nodes("suffix tree", "tree");
            newNode(-1, -1, false, "R");
        }

        private int newNode(int from, int to, boolean leaf, String name) {
            int v = start.size();
            start.add(from);
            stop.add(to);
            isLeaf.add(leaf);
            link.add(ROOT);
            parent.add(-1);
            children.add(new HashMap<>());
            drawn.add("");
            names.add(name);
            visual.add(tree.create(v, name));
            return v;
        }

        private int last(int v) {
            return isLeaf.get(v) ? end : stop.get(v);
        }

        private int edgeLength(int v) {
            return last(v) - start.get(v) + 1;
        }

        /** Make v the child of {@code above} on the link that begins with v's first character, and draw that link. */
        private void hang(int above, int v) {
            String label = s.substring(start.get(v), last(v) + 1);
            children.get(above).put(label.charAt(0), v);
            visual.get(above).setChild(label, visual.get(v));
            if (parent.get(v) == above && !drawn.get(v).isEmpty() && !drawn.get(v).equals(label)) {
                visual.get(above).setChild(drawn.get(v), null); // the old drawing of the same link
            }
            parent.set(v, above);
            drawn.set(v, label);
        }

        private void setLink(int v, int target) {
            link.set(v, target);
            visual.get(v).note("→" + names.get(target));
        }

        void showActive() {
            String edge = activeLength > 0 ? String.valueOf(s.charAt(activeEdge)) : "-";
            tree.pointer("active", visual.get(activeNode));
            t.set("active point", "(" + names.get(activeNode) + ", " + edge + ", " + activeLength + ")");
        }

        private void showRemainder(int i) {
            t.set("remainder", remainder);
            text.range("remainder", i - remainder + 1, i);
        }

        /** Phase i: add every suffix that ends with the character at position i. */
        public void extend(int i) {
            end = i; // rule 1: every leaf grows by one character, and no leaf is visited
            redrawLeaves();
            remainder++;
            showRemainder(i);
            int lastNew = -1; // the internal node made last in this phase, waiting for its suffix link
            while (remainder > 0) {
                if (activeLength == 0) activeEdge = i;
                char c = text.get(activeEdge);
                Integer next = children.get(activeNode).get(c);
                if (next == null) {
                    // Rule 2: nothing leaves the active node with this character. Hang a new leaf there.
                    newLeaf(activeNode, i);
                    if (lastNew >= 0) {
                        setLink(lastNew, activeNode);
                        lastNew = -1;
                    }
                } else {
                    int length = edgeLength(next);
                    if (activeLength >= length) {
                        // The active point lies beyond this link: walk down to the node at its end and try again.
                        activeEdge += length;
                        activeLength -= length;
                        activeNode = next;
                        showActive();
                        continue;
                    }
                    if (text.equal(start.get(next) + activeLength, text, i)) {
                        // Rule 3: the suffix is already in the tree. So are all shorter ones: the phase ends.
                        if (lastNew >= 0) {
                            setLink(lastNew, activeNode);
                            lastNew = -1;
                        }
                        activeLength++;
                        showActive();
                        t.note("'" + s.charAt(i) + "' already follows the active point: rule 3, the phase ends with "
                                + remainder + " suffix" + (remainder > 1 ? "es" : "") + " still to add");
                        break;
                    }
                    // Rule 2 inside a link: split it at the active point and hang a new leaf from the new node.
                    int middle = split(next);
                    newLeaf(middle, i);
                    if (lastNew >= 0) setLink(lastNew, middle);
                    lastNew = middle;
                }
                remainder--;
                showRemainder(i);
                if (activeNode == ROOT && activeLength > 0) {
                    activeLength--; // the next suffix is one character shorter: drop its first character
                    activeEdge = i - remainder + 1;
                } else if (activeNode != ROOT) {
                    activeNode = link.get(activeNode); // the same place for the next shorter suffix
                }
                showActive();
            }
        }

        private int newLeaf(int above, int i) {
            int leaf = newNode(i, -1, true, String.valueOf(i - remainder + 1)); // named by the suffix it ends
            leaves.add(leaf);
            hang(above, leaf);
            return leaf;
        }

        /** Put a new internal node on the link to {@code next}, {@code activeLength} characters down. */
        private int split(int next) {
            int above = activeNode;
            String old = drawn.get(next);
            t.note("Split the link \"" + old + "\" after \"" + old.substring(0, activeLength) + "\"");
            int from = start.get(next);
            int middle = newNode(from, from + activeLength - 1, false, String.valueOf((char) ('A' + internal)));
            internal++;
            hang(above, middle);
            start.set(next, from + activeLength);
            hang(middle, next);
            visual.get(above).setChild(old, null);
            return middle;
        }

        /** Only the drawing: each leaf's link ends at the global end, so in memory nothing changes. */
        private void redrawLeaves() {
            for (int leaf : leaves) hang(parent.get(leaf), leaf);
        }
    }

    public static void run(Json input, Tracer t) {
        t.legend("done", "Leaf");
        TracedText text = t.text("text", input.get("text").asString());
        SuffixTree tree = new SuffixTree(text, t);
        tree.tree.pointer("root", tree.visual.get(ROOT));
        tree.showActive();
        for (int i = 0; i < text.size(); i++) {
            text.pointer("i", i);
            t.set("end", i);
            tree.extend(i);
        }
        text.pointer("i", -1);
        if (tree.remainder > 0) { // only when the text does not end with a unique character
            text.range("remainder", 0, -1);
        }
        for (int leaf : tree.leaves) tree.visual.get(leaf).mark("done");
        t.note(tree.leaves.size() + " leaves, one for each suffix, and the $ keeps every suffix from ending inside another");
    }
}
