// Aho-Corasick: find every occurrence of several patterns in one pass over a text.
package topics.strings;

import algoviz.Json;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

/**
 * A trie of the patterns with a failure link at every node.
 *
 * <p>The patterns are distinct, non-empty strings of lowercase letters. A node stands for the
 * string spelled on the way down to it, and its failure link leads to the node for the
 * longest proper suffix of that string that is also in the trie.
 */
public final class AhoCorasick {
    private static final String ALPHABET = "abcdefghijklmnopqrstuvwxyz";

    /** One occurrence: where it starts and which pattern it is. */
    public record Match(int start, int pattern) {}

    private final Tracer t;
    private final List<String> patterns;
    private final TracedNodes nodes;
    private final TracedNode root;
    // Four facts about every node, by node id.
    private final List<String> spelled = new ArrayList<>();  // the letters from the root to the node
    private final List<Integer> ends = new ArrayList<>();  // the pattern that ends at the node, or -1
    private final List<TracedNode> fail = new ArrayList<>();  // where to carry on when no child fits
    private final List<TracedNode> output = new ArrayList<>();  // the nearest node along the failure links where a pattern ends

    public AhoCorasick(List<String> patterns, Tracer t) {
        this.t = t;
        this.patterns = patterns;
        nodes = t.nodes("trie", "tree");
        root = create("·", "");
        for (int index = 0; index < patterns.size(); index++) {
            insert(index, patterns.get(index));
        }
        link();
    }

    private TracedNode create(String label, String spelledSoFar) {
        TracedNode node = nodes.create(0, label);
        spelled.add(spelledSoFar);
        ends.add(-1);
        fail.add(null);
        output.add(null);
        return node;
    }

    /** Add one pattern to the trie, as in any trie. */
    private void insert(int index, String pattern) {
        t.note("Insert \"" + pattern + "\"");
        TracedNode cur = root;
        nodes.pointer("cur", cur);
        for (char ch : pattern.toCharArray()) {
            String letter = String.valueOf(ch);
            TracedNode child = cur.child(letter);
            if (child == null) {
                child = create(letter, spelled.get(cur.id()) + letter);
                cur.setChild(letter, child);
            }
            cur = child;
            nodes.pointer("cur", cur);
        }
        ends.set(cur.id(), index);
        cur.mark("done");
    }

    /** Give every node its failure link, level by level, so that shorter strings come first. */
    private void link() {
        t.note("Failure links, level by level. A node with no note falls back to the root");
        List<TracedNode> queue = new ArrayList<>();
        queue.add(root);
        for (int head = 0; head < queue.size(); head++) {
            TracedNode node = queue.get(head);
            for (char ch : ALPHABET.toCharArray()) {
                String letter = String.valueOf(ch);
                TracedNode child = node.child(letter);
                if (child == null) continue;
                nodes.pointer("cur", child);
                TracedNode target;
                if (node == root) {
                    target = root;  // one letter has no proper suffix but the empty string
                    nodes.pointer("fall", target);
                } else {
                    // The child's string is the parent's plus a letter, so its suffixes are the
                    // parent's suffixes plus that letter: start from the parent's failure link.
                    nodes.pointer("fall", fail.get(node.id()));
                    target = step(fail.get(node.id()), letter, "fall");
                }
                fail.set(child.id(), target);
                if (target != root) {
                    child.note("→" + spelled.get(target.id()));
                }
                output.set(child.id(), ends.get(target.id()) >= 0 ? target : output.get(target.id()));
                queue.add(child);
            }
        }
        nodes.drop("fall");
        nodes.drop("cur");
    }

    /**
     * The node for the longest suffix of node's string plus the letter that is in the trie.
     *
     * <p>Follows the child for the letter if there is one; otherwise falls back along failure
     * links until there is one, or until the root. The pointer named by the tag shows the walk.
     */
    private TracedNode step(TracedNode node, String letter, String tag) {
        while (node != root && node.child(letter) == null) {
            node = fail.get(node.id());
            nodes.pointer(tag, node);
        }
        TracedNode child = node.child(letter);
        if (child != null) {
            node = child;
            nodes.pointer(tag, node);
        }
        return node;
    }

    /** Every occurrence in the text, in the order found. */
    public List<Match> findAll(TracedText text) {
        List<Match> found = new ArrayList<>();
        List<String> shown = new ArrayList<>();
        TracedNode cur = root;
        nodes.pointer("cur", cur);
        for (int i = 0; i < text.size(); i++) {
            text.pointer("i", i);
            String letter = String.valueOf(text.get(i));
            cur = step(cur, letter, "cur");
            // Every pattern that ends here is a suffix of what cur spells: cur itself, then the output links.
            TracedNode hit = ends.get(cur.id()) >= 0 ? cur : output.get(cur.id());
            while (hit != null) {
                String pattern = patterns.get(ends.get(hit.id()));
                int start = i - pattern.length() + 1;
                found.add(new Match(start, ends.get(hit.id())));
                shown.add(pattern + " at " + start);
                nodes.pointer("hit", hit);
                text.range("match", start, i);
                t.set("matches", String.join(", ", shown));
                hit = output.get(hit.id());
            }
            if (ends.get(cur.id()) >= 0 || output.get(cur.id()) != null) {
                nodes.drop("hit");
            }
        }
        return found;
    }

    public static void run(Json input, Tracer t) {
        TracedText text = t.text("text", input.get("text").asString());
        List<String> patterns = new ArrayList<>();
        for (Json pattern : input.get("patterns").asList()) {
            patterns.add(pattern.asString());
        }
        AhoCorasick automaton = new AhoCorasick(patterns, t);
        List<Match> found = automaton.findAll(text);
        if (found.isEmpty()) t.note("None of the patterns occurs in the text");
    }
}
