// A rope: a long string kept as a binary tree of short pieces, so that joining two strings,
// cutting one in two, inserting and deleting move a few links instead of copying the text.
package topics.linear;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A string as a tree. A leaf holds a piece of the text; its value is the piece's length.
 *
 * <p>Every other node has two children, and its value is its weight: the number of characters
 * under its left child. The tree is not rebalanced.
 */
public final class Rope {
    /** The two trees a cut leaves: the part before it and the part after it. Either may be null. */
    private record Parts(TracedNode first, TracedNode second) {}

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<String> text = new ArrayList<>(); // text.get(id) is the piece held by leaf number id
    private TracedNode root;

    public Rope(Tracer t, List<String> pieces) {
        this.t = t;
        this.nodes = t.nodes("rope", "tree");
        root = build(pieces, 0, pieces.size());
        nodes.pointer("root", root);
    }

    /** A new leaf holding a piece of text. */
    private TracedNode leaf(String piece) {
        TracedNode node = nodes.create(piece.length(), piece);
        while (text.size() <= node.id()) {
            text.add("");
        }
        text.set(node.id(), piece);
        return node;
    }

    /** A balanced tree over pieces[lo, hi), or null if there are none. */
    private TracedNode build(List<String> pieces, int lo, int hi) {
        if (lo == hi) {
            return null;
        }
        if (hi - lo == 1) {
            return leaf(pieces.get(lo));
        }
        int mid = (lo + hi) / 2;
        TracedNode left = build(pieces, lo, mid);
        TracedNode right = build(pieces, mid, hi);
        int weight = length(left);
        TracedNode node = nodes.create(weight);
        node.setLeft(left);
        node.setRight(right);
        return node;
    }

    /** How many characters are under a node: its own value plus those of the nodes down its right side. */
    private static int length(TracedNode node) {
        int total = 0;
        while (node != null) {
            total += node.value(); // a weight counts the left subtree, so only the right one is still to add
            node = node.right();
        }
        return total;
    }

    /** The character at position i, counting from 0. The position must exist. */
    public char index(int i) {
        TracedNode node = root;
        t.set("i", i);
        nodes.pointer("cur", node);
        while (node.left() != null) {
            int weight = node.value();
            if (i < weight) {
                node = node.left();
            } else {
                i -= weight; // skip the whole left subtree
                t.set("i", i);
                node = node.right();
            }
            nodes.pointer("cur", node);
        }
        char letter = text.get(node.id()).charAt(i);
        nodes.drop("cur");
        return letter;
    }

    /** Join a second rope, built from {@code pieces}, to the end of this one. */
    public void concat(List<String> pieces) {
        TracedNode other = build(pieces, 0, pieces.size());
        if (other != null) {
            nodes.pointer("tail", other);
            join(other);
            nodes.drop("tail");
        }
    }

    /** Concatenate: one new root above this rope and the tree {@code other}. No text is copied. */
    private void join(TracedNode other) {
        if (other == null) {
            return;
        }
        if (root == null) {
            root = other;
            nodes.pointer("root", root);
            return;
        }
        int weight = length(root);
        TracedNode node = nodes.create(weight);
        nodes.pointer("root", node);
        node.setLeft(root);
        node.setRight(other);
        root = node;
    }

    /** Cut the rope after its first i characters. It keeps those; the rest is returned as a tree of its own. */
    public TracedNode split(int i) {
        TracedNode tail = cut(i);
        if (tail != null) {
            nodes.pointer("tail", tail);
        }
        return tail;
    }

    /** Throw away a tree that {@link #split} returned. */
    public void discard(TracedNode tail) {
        if (tail != null) {
            nodes.drop("tail");
            release(tail);
        }
    }

    /** Split, without showing where the second tree is. */
    private TracedNode cut(int i) {
        Parts parts = split(root, i);
        if (parts.first() != root) {
            root = parts.first();
            nodes.pointer("root", root);
        }
        return parts.second();
    }

    /** Cut the tree under {@code node} after its first i characters. */
    private Parts split(TracedNode node, int i) {
        if (node == null || i == 0) {
            return new Parts(null, node);
        }
        if (node.left() == null) {
            String piece = text.get(node.id());
            if (i == piece.length()) {
                return new Parts(node, null);
            }
            // The cut falls inside this piece: two shorter leaves replace it.
            TracedNode first = leaf(piece.substring(0, i));
            TracedNode second = leaf(piece.substring(i));
            nodes.free(node);
            return new Parts(first, second);
        }
        int weight = node.value();
        if (i < weight) {
            // The cut is in the left subtree: this node keeps what is after the cut.
            Parts parts = split(node.left(), i);
            if (node.left() != parts.second()) {
                node.setLeft(parts.second());
            }
            node.setValue(weight - i);
            return new Parts(parts.first(), node);
        }
        if (i == weight) {
            // The cut falls exactly between the two subtrees: this node is not needed any more.
            TracedNode first = node.left();
            TracedNode second = node.right();
            nodes.free(node);
            return new Parts(first, second);
        }
        // The cut is in the right subtree: this node keeps what is before the cut.
        Parts parts = split(node.right(), i - weight);
        if (parts.second() != null && node.right() != parts.first()) {
            node.setRight(parts.first());
        }
        return new Parts(node, parts.second());
    }

    /** Put a piece of text, not empty, in before position i: one split and two concatenations. */
    public void insert(int i, String piece) {
        TracedNode tail = split(i);
        TracedNode leaf = leaf(piece);
        join(leaf);
        if (tail != null) {
            join(tail);
            nodes.drop("tail");
        }
    }

    /** Remove the characters from position i up to but not including j: two splits and one concatenation. */
    public void delete(int i, int j) {
        TracedNode tail = split(j);
        TracedNode middle = cut(i);
        release(middle);
        if (tail != null) {
            join(tail);
            nodes.drop("tail");
        }
    }

    /** Free every node of a tree that has been cut off. */
    private void release(TracedNode node) {
        if (node == null) {
            return;
        }
        release(node.left());
        release(node.right());
        nodes.free(node);
    }

    /** The text under a node, read off its leaves from left to right. Untraced. */
    public String stringUnder(TracedNode node) {
        if (node == null) {
            return "";
        }
        if (node.left() == null) {
            return text.get(node.id());
        }
        return stringUnder(node.left()) + stringUnder(node.right());
    }

    /** The whole text. Untraced. */
    @Override
    public String toString() {
        return stringUnder(root);
    }

    private static List<String> stringsOf(Json list) {
        List<String> strings = new ArrayList<>();
        for (Json item : list.asList()) {
            strings.add(item.asString());
        }
        return strings;
    }

    public static void run(Json input, Tracer t) {
        Rope rope = new Rope(t, stringsOf(input.get("pieces")));
        t.set("text", rope.toString());
        TracedNode cutOff = null; // what the last split cut off: shown until the next operation
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            rope.discard(cutOff);
            cutOff = null;
            if (name.equals("index")) {
                int i = operation.get(1).asInt();
                char letter = rope.index(i);
                t.note("Character " + i + " is \"" + letter + "\"");
            } else if (name.equals("concat")) {
                rope.concat(stringsOf(operation.get(1)));
                t.set("text", rope.toString());
            } else if (name.equals("split")) {
                int i = operation.get(1).asInt();
                cutOff = rope.split(i);
                t.set("text", rope.toString());
                t.note("Split after " + i + " characters: \"" + rope + "\" and \"" + rope.stringUnder(cutOff) + "\"");
            } else if (name.equals("insert")) {
                int i = operation.get(1).asInt();
                String piece = operation.get(2).asString();
                t.note("Insert \"" + piece + "\" before character " + i + ": split there, then join on the piece and the rest");
                rope.insert(i, piece);
                t.set("text", rope.toString());
            } else if (name.equals("delete")) {
                int i = operation.get(1).asInt();
                int j = operation.get(2).asInt();
                t.note("Delete characters " + i + " up to " + j + ": split at both ends, then join the outer parts");
                rope.delete(i, j);
                t.set("text", rope.toString());
            }
        }
    }
}
