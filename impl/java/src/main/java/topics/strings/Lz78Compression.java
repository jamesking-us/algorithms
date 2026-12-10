// LZ78 compression: send each new phrase as the number of the longest phrase already known and one more character.
package topics.strings;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class Lz78Compression {
    private Lz78Compression() {}

    public static final int INDEX = 0, CHAR = 1; // the rows of the output table: one column for each pair sent
    public static final String NONE = "-"; // the character of a last pair that has none: the input ended inside a known phrase

    /** One pair sent: the number of a known phrase and the character after it ("" for none). */
    public record Pair(int index, String ch) {}

    /**
     * The phrases with their numbers, kept as a trie: the path from the root to a node spells its phrase.
     *
     * <p>Phrase 0 is the empty phrase, at the root. A phrase one character longer is a child,
     * reached through a link named by that character.
     */
    public static final class Dictionary {
        final TracedNodes nodes;
        final TracedNode root;
        final List<String> phrases = new ArrayList<>(); // by number
        final List<TracedNode> byIndex = new ArrayList<>();

        public Dictionary(Tracer t) {
            nodes = t.nodes("dictionary", "tree");
            root = nodes.create(0, "·");
            root.note("0");
            phrases.add("");
            byIndex.add(root);
        }

        /** Give the phrase of {@code parent} followed by {@code ch} the next number. */
        TracedNode add(TracedNode parent, char ch) {
            int index = phrases.size();
            String phrase = phrases.get(parent.peek()) + ch;
            TracedNode node = nodes.create(index, phrase);
            node.note(String.valueOf(index));
            parent.setChild(String.valueOf(ch), node);
            phrases.add(phrase);
            byIndex.add(node);
            return node;
        }
    }

    /** Read the longest known phrase plus one character, send that as a pair, and add it to the dictionary. */
    public static List<Pair> compress(TracedText source, Dictionary dictionary, TracedGrid output) {
        TracedNodes nodes = dictionary.nodes;
        List<Pair> pairs = new ArrayList<>();
        int n = source.size();
        int start = 0; // where the current phrase begins
        TracedNode node = dictionary.root;
        nodes.pointer("phrase", node);
        for (int i = 0; i < n; i++) {
            char ch = source.get(i);
            TracedNode longer = node.child(String.valueOf(ch));
            if (longer != null) {
                node = longer; // the phrase so far, one character longer, is known: keep going
                nodes.pointer("phrase", node);
                source.range("phrase", start, i);
                continue;
            }
            // The longest known phrase followed by ch is new: send it as a pair and learn it.
            int index = node.value();
            output.set(INDEX, pairs.size(), index);
            output.setText(CHAR, pairs.size(), String.valueOf(ch));
            pairs.add(new Pair(index, String.valueOf(ch)));
            dictionary.add(node, ch);
            source.range("encoded part", 0, i);
            if (i > start) {
                source.range("phrase", 0, -1);
            }
            start = i + 1;
            node = dictionary.root;
            nodes.pointer("phrase", node);
        }
        if (node != dictionary.root) {
            // The input ended inside a phrase that is already known: send its number with no character.
            int index = node.value();
            output.set(INDEX, pairs.size(), index);
            output.setText(CHAR, pairs.size(), NONE);
            pairs.add(new Pair(index, ""));
            source.range("encoded part", 0, n - 1);
            source.range("phrase", 0, -1);
        }
        nodes.drop("phrase");
        return pairs;
    }

    /** Rebuild the text from the pairs alone. Pair k teaches the decoder phrase k: phrase {@code index} plus the character. */
    public static String decompress(TracedGrid output, List<Pair> pairs, Dictionary dictionary, TracedText decoded, Tracer t) {
        TracedNodes nodes = dictionary.nodes;
        dictionary.root.mark("visited");
        for (int k = 0; k < pairs.size(); k++) {
            int index = output.get(INDEX, k);
            output.get(CHAR, k);
            String ch = pairs.get(k).ch(); // the table shows the character; the pairs keep it
            nodes.pointer("pair", dictionary.byIndex.get(index));
            decoded.append(dictionary.phrases.get(index) + ch);
            if (!ch.isEmpty()) {
                dictionary.byIndex.get(k + 1).mark("visited"); // learned: phrase index followed by ch
            }
        }
        nodes.drop("pair");
        t.note("The decoder rebuilt the text and learned the same " + (dictionary.phrases.size() - 1) + " phrases");
        return decoded.toString();
    }

    public static void run(Json input, Tracer t) {
        String text = input.get("text").asString();
        t.legend("visited", "Learned");
        TracedText source = t.text("input", text);
        Dictionary dictionary = new Dictionary(t);
        // At most one pair per character, so the output has room for as many pairs as the input has characters.
        List<String> columns = new ArrayList<>();
        for (int k = 0; k < text.length(); k++) columns.add(String.valueOf(k + 1));
        TracedGrid output = t.table("output", List.of("index", "char"), columns);
        List<Pair> pairs = compress(source, dictionary, output);
        t.note(text.length() + " characters became " + pairs.size() + " pairs");
        TracedText decoded = t.text("decoded", "");
        decompress(output, pairs, dictionary, decoded, t);
    }
}
