// LZW compression: grow a dictionary of phrases while coding, and send only the numbers of phrases.
package topics.strings;

import algoviz.Json;
import algoviz.TracedList;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class LzwCompression {
    private LzwCompression() {}

    /**
     * The phrases with their codes, kept as a trie: the path from the root to a node spells its phrase.
     *
     * <p>The node of a phrase is labelled with the phrase and shows its code beside it. A phrase
     * one character longer is a child of it, reached through a link named by that character.
     */
    public static final class Dictionary {
        final TracedNodes nodes;
        final TracedNode root;
        final List<String> phrases = new ArrayList<>(); // by code
        final List<TracedNode> byCode = new ArrayList<>();

        public Dictionary(String alphabet, Tracer t) {
            nodes = t.nodes("dictionary", "tree");
            root = nodes.create(-1, "·");
            for (char ch : alphabet.toCharArray()) add(root, ch);
        }

        /** Give the phrase of {@code parent} followed by {@code ch} the next free code. */
        TracedNode add(TracedNode parent, char ch) {
            int code = size();
            String phrase = (parent == root ? "" : phrases.get(parent.peek())) + ch;
            TracedNode node = nodes.create(code, phrase);
            node.note(String.valueOf(code));
            parent.setChild(String.valueOf(ch), node);
            phrases.add(phrase);
            byCode.add(node);
            return node;
        }

        public int size() {
            return phrases.size();
        }
    }

    /** Read the longest phrase already in the dictionary, send its code, and add that phrase plus the next character. */
    public static int[] compress(TracedText source, Dictionary dictionary, TracedList output) {
        TracedNodes nodes = dictionary.nodes;
        int n = source.size();
        int start = 0; // where the current phrase begins
        char first = source.get(0);
        TracedNode node = dictionary.root.child(String.valueOf(first));
        nodes.pointer("phrase", node);
        source.range("phrase", 0, 0);
        for (int i = 1; i < n; i++) {
            char ch = source.get(i);
            TracedNode longer = node.child(String.valueOf(ch));
            if (longer != null) {
                node = longer; // the phrase so far, one character longer, is known: keep going
                nodes.pointer("phrase", node);
                source.range("phrase", start, i);
                continue;
            }
            output.append(node.value()); // the longest known phrase ends before i: send its code
            source.range("sent", 0, i - 1);
            dictionary.add(node, ch);
            start = i;
            node = dictionary.root.child(String.valueOf(ch));
            nodes.pointer("phrase", node);
            source.range("phrase", i, i);
        }
        output.append(node.value());
        source.range("sent", 0, n - 1);
        source.range("phrase", 0, -1);
        nodes.drop("phrase");
        return output.toArray();
    }

    /**
     * Rebuild the text and, one step behind the encoder, the same dictionary.
     *
     * <p>The decoder starts knowing only the single characters, marked as learned. Each code
     * teaches it one more phrase: the phrase before followed by the first character of this one.
     */
    public static String decompress(TracedList codes, Dictionary dictionary, int alphabetSize, TracedText decoded, Tracer t) {
        TracedNodes nodes = dictionary.nodes;
        for (int code = 0; code < alphabetSize; code++) dictionary.byCode.get(code).mark("visited");
        int known = alphabetSize;
        String previous = "";
        for (int k = 0; k < codes.size(); k++) {
            int code = codes.get(k);
            t.set("code", code);
            String phrase;
            if (code < known) {
                phrase = dictionary.phrases.get(code);
            } else {
                // The encoder added this code just before sending it: the phrase before, plus its own first character.
                t.note("Code " + code + " is not known yet: it can only be " + previous
                        + " plus its own first character, " + previous.charAt(0));
                phrase = previous + previous.charAt(0);
            }
            nodes.pointer("code", dictionary.byCode.get(code));
            decoded.append(phrase);
            if (!previous.isEmpty()) {
                dictionary.byCode.get(known).mark("visited"); // learned: the phrase before plus the first character of this one
                known++;
            }
            previous = phrase;
        }
        nodes.drop("code");
        t.set("code", null);
        t.note("The decoder rebuilt the text and learned the same " + dictionary.size() + " phrases");
        return decoded.toString();
    }

    public static void run(Json input, Tracer t) {
        String text = input.get("text").asString();
        // A real coder starts with all 256 byte values.
        StringBuilder alphabet = new StringBuilder();
        text.chars().distinct().sorted().forEach(ch -> alphabet.append((char) ch));
        t.legend("visited", "Learned");
        TracedText source = t.text("input", text);
        Dictionary dictionary = new Dictionary(alphabet.toString(), t);
        TracedList output = t.list("output");
        int[] codes = compress(source, dictionary, output);
        t.note(text.length() + " characters became " + codes.length + " codes");
        TracedText decoded = t.text("decoded", "");
        decompress(output, dictionary, alphabet.length(), decoded, t);
    }
}
