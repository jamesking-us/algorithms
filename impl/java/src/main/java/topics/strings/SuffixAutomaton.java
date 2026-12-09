// Suffix automaton: the smallest automaton that accepts every substring of a text, built one character at a time.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;
import java.util.TreeSet;

/**
 * States joined by transitions, each labelled with a character.
 *
 * <p>A state stands for a set of substrings that end at the same places in the text. {@code len} is
 * the length of the longest of them, and the suffix {@code link} leads to the state of the longest
 * suffix that ends at more places. Reading a substring from state 0 along the transitions
 * always ends in a state; reading anything else falls off.
 */
public final class SuffixAutomaton {
    private static final int LEN = 0; // the columns of the table of states
    private static final int LINK = 1;

    private final Tracer t;
    private final List<Character> alphabet = new ArrayList<>();
    private final TracedGrid table;
    private final TracedNodes graph;
    private final List<TracedNode> nodes = new ArrayList<>(); // node s is state s
    private int last;

    public SuffixAutomaton(TracedText text, Tracer t) {
        this.t = t;
        TreeSet<Character> letters = new TreeSet<>();
        for (char c : text.toString().toCharArray()) letters.add(c);
        alphabet.addAll(letters);
        int rows = Math.max(text.size() + 1, 2 * text.size() - 1); // the most states a text of n characters can need
        List<String> labels = new ArrayList<>();
        for (int s = 0; s < rows; s++) labels.add(String.valueOf(s));
        table = t.table("states", labels, List.of("len", "link"));
        graph = t.nodes("automaton", "tree");
        last = newState(0); // state 0 stands for the empty string
        table.set(0, LINK, -1);
    }

    public TracedNodes graph() {
        return graph;
    }

    private int newState(int length) {
        TracedNode node = graph.create(nodes.size());
        nodes.add(node);
        table.set(node.id(), LEN, length);
        return node.id();
    }

    /** The suffix link of state p, shown by moving the pointer {@code name} there (-1 from state 0). */
    private int follow(int p, String name) {
        p = table.get(p, LINK);
        if (p >= 0) {
            graph.pointer(name, nodes.get(p));
        }
        return p;
    }

    /** Add one character to the end of the text read so far. */
    public void extend(char ch) {
        String letter = String.valueOf(ch);
        int lastLen = table.get(last, LEN);
        int cur = newState(lastLen + 1);
        graph.pointer("cur", nodes.get(cur));
        // Every suffix of the old text that cannot yet be followed by the letter gets a transition to cur.
        int p = last;
        graph.pointer("p", nodes.get(p));
        while (p >= 0 && nodes.get(p).child(letter) == null) {
            nodes.get(p).setChild(letter, nodes.get(cur));
            p = follow(p, "p");
        }
        if (p < 0) {
            table.set(cur, LINK, 0); // no shorter suffix occurred before: link to the empty string
        } else {
            int q = nodes.get(p).child(letter).id();
            graph.pointer("q", nodes.get(q));
            int pLen = table.get(p, LEN);
            int qLen = table.get(q, LEN);
            if (pLen + 1 == qLen) {
                table.set(cur, LINK, q); // q's longest string is exactly the suffix: link to it
            } else {
                // q also holds longer strings that do not end here: split off a clone for the shorter ones.
                int clone = newState(pLen + 1);
                graph.pointer("clone", nodes.get(clone));
                int qLink = table.get(q, LINK);
                table.set(clone, LINK, qLink);
                for (char c : alphabet) {
                    TracedNode target = nodes.get(q).child(String.valueOf(c));
                    if (target != null) {
                        nodes.get(clone).setChild(String.valueOf(c), target);
                    }
                }
                while (p >= 0 && nodes.get(p).child(letter) == nodes.get(q)) {
                    nodes.get(p).setChild(letter, nodes.get(clone));
                    p = follow(p, "p");
                }
                table.set(q, LINK, clone);
                table.set(cur, LINK, clone);
                graph.drop("clone");
            }
            graph.drop("q");
        }
        graph.drop("p");
        last = cur;
        graph.pointer("last", nodes.get(cur));
    }

    /** The states of the text's suffixes: last, and everything along its suffix links. */
    public void markSuffixes() {
        int p = last;
        while (p > 0) {
            nodes.get(p).mark("done");
            p = table.get(p, LINK);
        }
    }

    /** Each state s stands for len[s] - len[link[s]] different substrings, and no two states share one. */
    public int countDistinct() {
        int total = 0;
        for (int s = 1; s < nodes.size(); s++) {
            int longest = table.get(s, LEN);
            int link = table.get(s, LINK);
            int shortest = table.get(link, LEN) + 1;
            total += longest - shortest + 1;
            t.set("distinct substrings", total);
        }
        return total;
    }

    public static void run(Json input, Tracer t) {
        TracedText text = t.text("text", input.get("text").asString());
        SuffixAutomaton automaton = new SuffixAutomaton(text, t);
        for (int i = 0; i < text.size(); i++) {
            text.pointer("i", i);
            automaton.extend(text.get(i));
            text.range("read", 0, i);
        }
        text.pointer("i", -1);
        automaton.graph().drop("cur");
        t.note("Mark the final states: from last along the suffix links, the states that reading a suffix of the text ends in");
        automaton.markSuffixes();
        automaton.countDistinct();
    }
}
