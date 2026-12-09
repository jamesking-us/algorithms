// A radix tree: a trie in which every chain of single children is squeezed into one link that carries a string.
package topics.trees;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

/**
 * Stores words: non-empty strings of lowercase letters.
 *
 * <p>Every link carries one or more letters, and the links out of one node all begin with
 * different letters. Apart from the root, a node exists only where a word ends or where
 * two or more words part: no node is there just to pass one letter on.
 */
public final class RadixTree {
    private static final String ALPHABET = "abcdefghijklmnopqrstuvwxyz";

    private final Tracer t;
    private final TracedNodes nodes;
    private final List<Boolean> endsWord = new ArrayList<>();  // does a word end at this node? By node id.
    private final List<String[]> labels = new ArrayList<>();  // by node id: the label of the link that starts with each letter, or ""
    private final List<TracedNode> marked = new ArrayList<>();  // word ends still marked by the last prefix query
    private String inside = "";  // set by walk: the label of the link that the text ended inside, or ""
    private String beyond = "";  // set by walk: the letters of that link that lie beyond the end of the text
    private final TracedNode root;

    public RadixTree(Tracer t) {
        this.t = t;
        nodes = t.nodes("tree", "tree");
        root = create();
    }

    /** How many leading letters two strings share. */
    private static int commonPrefix(String a, String b) {
        int count = 0;
        while (count < a.length() && count < b.length() && a.charAt(count) == b.charAt(count)) {
            count++;
        }
        return count;
    }

    /** Add a word. Returns false if it was already there. */
    public boolean insert(String word) {
        clearMarks();
        t.note("Insert \"" + word + "\"");
        TracedNode cur = root;
        nodes.pointer("cur", cur);
        int done = 0;
        while (done < word.length()) {
            progress(word, done);
            String rest = word.substring(done);
            String label = labelFor(cur, rest.charAt(0));
            if (label.isEmpty()) {
                // Nothing below starts with the next letter: the whole rest becomes one new link.
                TracedNode leaf = create();
                link(cur, rest, leaf);
                cur = leaf;
                done = word.length();
            } else {
                int shared = commonPrefix(label, rest);
                TracedNode child = cur.child(label);
                if (shared < label.length()) {
                    child = split(cur, label, shared, rest);
                }
                cur = child;
                done += shared;
            }
            nodes.pointer("cur", cur);
        }
        progress(word, done);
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

    /** Put a node on the link `label` below `above`, after its first `shared` letters. Returns the new node. */
    private TracedNode split(TracedNode above, String label, int shared, String rest) {
        String head = label.substring(0, shared);
        String tail = label.substring(shared);
        if (shared == rest.length()) {
            t.note("\"" + rest + "\" ends inside the link \"" + label + "\": split it into \"" + head + "\" and \"" + tail
                    + "\" to make a node where the word ends");
        } else {
            t.note("The link \"" + label + "\" and \"" + rest + "\" part after \"" + head + "\": split it into \"" + head
                    + "\" and \"" + tail + "\"");
        }
        TracedNode below = above.child(label);
        TracedNode middle = create();
        link(middle, tail, below);
        above.setChild(label, null);
        link(above, head, middle);
        return middle;
    }

    /** Is exactly this word stored? */
    public boolean contains(String word) {
        clearMarks();
        t.note("Search for the word \"" + word + "\"");
        TracedNode end = walk(word);
        boolean found = false;
        if (end != null) {
            if (!inside.isEmpty()) {
                t.note("\"" + word + "\" ends inside the link \"" + inside + "\", where there is no node: it is not stored");
            } else if (endsWord.get(end.id())) {
                found = true;
                t.note("A word ends here: \"" + word + "\" is stored");
            } else {
                t.note("No word ends here: \"" + word + "\" is only the start of longer words");
            }
        }
        nodes.drop("cur");
        return found;
    }

    /** Every stored word that begins with this prefix, in alphabetical order. */
    public List<String> startsWith(String prefix) {
        clearMarks();
        t.note("Find the words that start with \"" + prefix + "\"");
        t.set("found", "nothing");
        List<String> found = new ArrayList<>();
        TracedNode top = walk(prefix);
        if (top != null) {
            if (!inside.isEmpty()) {
                nodes.pointer("cur", top);
                t.note("\"" + prefix + "\" ended inside the link \"" + inside
                        + "\" above this node: every word at or below it starts with \"" + prefix + "\"");
            } else {
                t.note("Every word at or below this node starts with \"" + prefix + "\"");
            }
            collect(top, prefix + beyond, found);
        }
        nodes.drop("cur");
        return found;
    }

    /**
     * Follow the text down from the root.
     *
     * <p>Returns the node where it ends. If it ends inside a link, returns the node below that
     * link, and leaves the link's label in `inside` and its unused letters in `beyond`.
     * Returns null if the tree parts from the text.
     */
    private TracedNode walk(String text) {
        inside = "";
        beyond = "";
        TracedNode cur = root;
        nodes.pointer("cur", cur);
        int done = 0;
        while (done < text.length()) {
            progress(text, done);
            String rest = text.substring(done);
            String label = labelFor(cur, rest.charAt(0));
            if (label.isEmpty()) {
                t.note("No link below this node starts with \"" + rest.charAt(0) + "\": nothing stored starts with \""
                        + text + "\"");
                return null;
            }
            int shared = commonPrefix(label, rest);
            if (shared < label.length() && shared < rest.length()) {
                t.note("The link \"" + label + "\" and \"" + rest + "\" part after \"" + label.substring(0, shared)
                        + "\": nothing stored starts with \"" + text + "\"");
                return null;
            }
            cur = cur.child(label);
            if (shared < label.length()) {
                inside = label;
                beyond = label.substring(shared);
                done = text.length();
            } else {
                done += shared;
                nodes.pointer("cur", cur);
            }
        }
        progress(text, done);
        return cur;
    }

    /** Visit the subtree under the node, whose path spells `text`, and add its words to `found` in order. */
    private void collect(TracedNode node, String text, List<String> found) {
        if (endsWord.get(node.id())) {
            found.add(text);
            node.mark("path");
            marked.add(node);
            t.set("found", String.join(", ", found));
        }
        for (char letter : ALPHABET.toCharArray()) {
            String label = labelFor(node, letter);
            if (!label.isEmpty()) {
                TracedNode below = node.child(label);
                nodes.pointer("cur", below);
                collect(below, text + label, found);
            }
        }
    }

    /** A new node with no links. */
    private TracedNode create() {
        endsWord.add(false);
        String[] none = new String[ALPHABET.length()];
        Arrays.fill(none, "");
        labels.add(none);
        return nodes.create(0, "·");
    }

    /** The label of the link below the node that starts with the letter, or "" if there is none. */
    private String labelFor(TracedNode node, char letter) {
        return labels.get(node.id())[letter - 'a'];
    }

    /** Hang `below` under `above` on a link that carries `label`, in place of any link with the same first letter. */
    private void link(TracedNode above, String label, TracedNode below) {
        labels.get(above.id())[label.charAt(0) - 'a'] = label;
        above.setChild(label, below);
    }

    /** Show how much of the text has been matched: a bar stands between the matched letters and the rest. */
    private void progress(String text, int done) {
        t.set("matched", text.substring(0, done) + "|" + text.substring(done));
    }

    /** Turn the word ends that the last prefix query marked back into plain word ends. */
    private void clearMarks() {
        for (TracedNode node : marked) {
            node.mark("done");
        }
        marked.clear();
    }

    /** Every stored word in alphabetical order, untraced. */
    public List<String> words() {
        List<String> found = new ArrayList<>();
        gather(root, "", found);
        return found;
    }

    private void gather(TracedNode node, String text, List<String> found) {
        if (endsWord.get(node.id())) {
            found.add(text);
        }
        for (char letter : ALPHABET.toCharArray()) {
            String label = labelFor(node, letter);
            if (!label.isEmpty()) {
                gather(node.child(label), text + label, found);
            }
        }
    }

    public static void run(Json input, Tracer t) {
        RadixTree tree = new RadixTree(t);
        for (Json operation : input.get("operations").asList()) {
            String name = operation.get(0).asString();
            String word = operation.get(1).asString();
            switch (name) {
                case "insert" -> tree.insert(word);
                case "contains" -> tree.contains(word);
                case "starts_with" -> tree.startsWith(word);
                default -> throw new IllegalArgumentException("unknown operation: " + name);
            }
        }
    }
}
