// A trie: a tree of letters in which the path from the root to a node spells a prefix.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/** Stores words: non-empty strings of lowercase letters. */
public final class Trie {
    private static final String ALPHABET = "abcdefghijklmnopqrstuvwxyz";

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Boolean> endsWord = new ArrayList<>();  // does a word end at this node? By node id.
    private final TracedNode root;

    public Trie(Tracer t) {
        this.t = t;
        nodes = t.nodes("trie", "tree");
        root = nodes.create(0, "·");
        endsWord.add(false);
    }

    /** Add a word. Returns false if it was already there. */
    public boolean insert(String word) {
        t.note("Insert \"" + word + "\"");
        TracedNode cur = root;
        nodes.pointer("cur", cur);
        for (char ch : word.toCharArray()) {
            String letter = String.valueOf(ch);
            TracedNode child = cur.child(letter);
            if (child == null) {
                child = nodes.create(0, letter);
                endsWord.add(false);
                cur.setChild(letter, child);
            }
            cur = child;
            nodes.pointer("cur", cur);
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
        t.note("Search for the word \"" + word + "\"");
        TracedNode end = walk(word);
        boolean found = end != null && endsWord.get(end.id());
        if (found) {
            t.note("A word ends here: \"" + word + "\" is stored");
        } else if (end != null) {
            t.note("No word ends here: \"" + word + "\" is only the start of longer words");
        }
        nodes.drop("cur");
        return found;
    }

    /** Does any stored word begin with this prefix? */
    public boolean startsWith(String prefix) {
        t.note("Search for the prefix \"" + prefix + "\"");
        TracedNode end = walk(prefix);
        if (end != null) {
            t.note("Every letter was matched: at least one word starts with \"" + prefix + "\"");
        }
        nodes.drop("cur");
        return end != null;
    }

    /** Follow the letters of the text down from the root. Returns the node reached, or null. */
    private TracedNode walk(String text) {
        TracedNode cur = root;
        nodes.pointer("cur", cur);
        for (char ch : text.toCharArray()) {
            String letter = String.valueOf(ch);
            TracedNode child = cur.child(letter);
            if (child == null) {
                t.note("No \"" + letter + "\" below this node: nothing stored starts with \"" + text + "\"");
                return null;
            }
            cur = child;
            nodes.pointer("cur", cur);
        }
        return cur;
    }

    /** Every stored word in alphabetical order, untraced. */
    public List<String> words() {
        List<String> found = new ArrayList<>();
        collect(root, "", found);
        return found;
    }

    private void collect(TracedNode node, String prefix, List<String> found) {
        if (endsWord.get(node.id())) {
            found.add(prefix);
        }
        for (char ch : ALPHABET.toCharArray()) {
            String letter = String.valueOf(ch);
            TracedNode child = node.child(letter);
            if (child != null) {
                collect(child, prefix + letter, found);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        Trie trie = new Trie(t);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            String word = operation.get(1).asString();
            switch (name) {
                case "insert" -> trie.insert(word);
                case "contains" -> trie.contains(word);
                case "starts_with" -> trie.startsWith(word);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
