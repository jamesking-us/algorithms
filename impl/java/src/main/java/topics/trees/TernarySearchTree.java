// A ternary search tree: a trie whose nodes hold one letter and three links, to smaller letters, to the next letter, and to larger letters.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * Stores words: non-empty strings of lowercase letters.
 *
 * <p>Each node holds one letter (its value is the letter's character code). Along the
 * {@code <} and {@code >} links the letters of one position form a binary search tree; following
 * {@code =} moves on to the next position. A word is stored if its walk ends at a marked node.
 */
public final class TernarySearchTree {
    private static final String LESS = "<"; // to letters that come before this one, in the same position of a word
    private static final String MATCH = "="; // to the next letter of the words that have this letter here
    private static final String MORE = ">"; // to letters that come after this one, in the same position

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Boolean> endsWord = new ArrayList<>(); // does a word end at this node? By node id.
    private final List<TracedNode> marked = new ArrayList<>(); // word ends the last prefix search marked as found
    private TracedNode root;

    public TernarySearchTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
    }

    /** Add a word, creating the nodes its walk is missing. Returns false if it was already there. */
    public boolean insert(String word) {
        clearMarks();
        t.note("Insert \"" + word + "\"");
        if (root == null) {
            root = create(word.charAt(0));
            nodes.pointer("root", root);
        }
        TracedNode cur = root;
        int i = 0;
        t.set("letter", String.valueOf(word.charAt(i)));
        while (true) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            int letter = word.charAt(i);
            String side;
            if (letter < here) {
                side = LESS;
            } else if (letter > here) {
                side = MORE;
            } else if (i == word.length() - 1) {
                break; // the last letter matches: the word ends at this node
            } else {
                side = MATCH;
                i++;
                t.set("letter", String.valueOf(word.charAt(i)));
            }
            TracedNode child = cur.child(side);
            if (child == null) {
                child = create(word.charAt(i));
                cur.setChild(side, child);
            }
            cur = child;
        }
        boolean added = !endsWord.get(cur.id());
        if (added) {
            endsWord.set(cur.id(), true);
            cur.mark("done");
        } else {
            t.note("\"" + word + "\" is already stored: nothing changes");
        }
        nodes.drop("cur");
        return added;
    }

    /** Is exactly this word stored? */
    public boolean contains(String word) {
        clearMarks();
        t.note("Search for \"" + word + "\"");
        TracedNode end = walk(word);
        boolean found = end != null && endsWord.get(end.id());
        if (found) {
            t.note("A word ends here: \"" + word + "\" is stored");
        } else if (end != null) {
            t.note("No word ends here: \"" + word + "\" is only the start of longer words");
        }
        if (root != null) {
            nodes.drop("cur");
        }
        return found;
    }

    /** Every stored word that starts with {@code prefix}, in alphabetical order. */
    public List<String> withPrefix(String prefix) {
        clearMarks();
        t.note("Find the words that start with \"" + prefix + "\"");
        List<String> found = new ArrayList<>();
        TracedNode end = walk(prefix);
        if (end != null) {
            t.note("Every word that starts with \"" + prefix + "\" ends at this node or below its \"=\" link");
            if (endsWord.get(end.id())) {
                addFound(end, prefix, found);
            }
            collect(end.child(MATCH), prefix, found);
        }
        t.set("found", found.isEmpty() ? "none" : String.join(", ", found));
        if (root != null) {
            nodes.drop("cur");
        }
        return found;
    }

    /** Follow the letters of {@code text} down from the root. Returns the node of its last letter, or null. */
    private TracedNode walk(String text) {
        TracedNode cur = root;
        int i = 0;
        t.set("letter", String.valueOf(text.charAt(i)));
        while (cur != null) {
            nodes.pointer("cur", cur);
            int here = cur.value();
            int letter = text.charAt(i);
            String side;
            if (letter < here) {
                side = LESS;
            } else if (letter > here) {
                side = MORE;
            } else if (i == text.length() - 1) {
                return cur;
            } else {
                side = MATCH;
                i++;
                t.set("letter", String.valueOf(text.charAt(i)));
            }
            TracedNode child = cur.child(side);
            if (child == null) {
                t.note("No \"" + side + "\" link here: nothing stored starts with \"" + text.substring(0, i + 1) + "\"");
            }
            cur = child;
        }
        return null;
    }

    /** Add every word in this subtree to {@code found}, in alphabetical order: &lt; side, this node, = side, &gt; side. */
    private void collect(TracedNode node, String prefix, List<String> found) {
        if (node == null) {
            return;
        }
        collect(node.child(LESS), prefix, found);
        nodes.pointer("cur", node);
        String word = prefix + (char) node.peek();
        if (endsWord.get(node.id())) {
            addFound(node, word, found);
        }
        collect(node.child(MATCH), word, found);
        collect(node.child(MORE), prefix, found);
    }

    private void addFound(TracedNode node, String word, List<String> found) {
        found.add(word);
        node.mark("path");
        marked.add(node);
    }

    private TracedNode create(char letter) {
        endsWord.add(false);
        return nodes.create(letter, String.valueOf(letter));
    }

    /** Found words go back to being plain word ends. */
    private void clearMarks() {
        for (TracedNode node : marked) {
            node.mark("done");
        }
        marked.clear();
    }

    public static void run(Json input, Tracer t) {
        TernarySearchTree tree = new TernarySearchTree(t);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            String word = operation.get(1).asString();
            switch (name) {
                case "insert" -> tree.insert(word);
                case "contains" -> tree.contains(word);
                case "with_prefix" -> tree.withPrefix(word);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
