// CYK parsing: decide whether a grammar in Chomsky normal form derives a sentence, shortest pieces first.
package topics.dynamicprogramming;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedNode;
import algoviz.TracedNodes;
import algoviz.TracedText;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.List;

public final class CykParsing {
    private CykParsing() {}

    /** A rule head -> left right, as indices into the nonterminals. */
    public record Binary(int head, int left, int right) {}

    /** A rule head -> terminal. */
    public record Unary(int head, char terminal) {}

    /**
     * A grammar in Chomsky normal form. Every rule is either A -> B C (binary, as indices into the
     * nonterminals) or A -> a (unary: a nonterminal index and one character). The first
     * nonterminal is the start symbol.
     */
    private static final class Parser {
        private final Tracer t;
        private final List<String> nonterminals;
        private final List<Binary> binary;
        private final List<Unary> unary;
        private final int n;
        private final TracedGrid derives;
        private final TracedText words;

        Parser(Tracer t, List<String> nonterminals, List<Binary> binary, List<Unary> unary, String sentence) {
            this.t = t;
            this.nonterminals = nonterminals;
            this.binary = binary;
            this.unary = unary;
            this.n = sentence.length();
            // One row per nonterminal and one column per piece of the sentence, shortest pieces first.
            // A 1 in row A, column "aab" means that A derives "aab".
            List<String> pieces = new ArrayList<>();
            for (int length = 1; length <= n; length++) {
                for (int start = 0; start + length <= n; start++) {
                    pieces.add(sentence.substring(start, start + length));
                }
            }
            this.derives = t.table("derives", nonterminals, pieces);
            this.words = t.text("sentence", sentence);
        }

        /** The column of the piece that starts at {@code start} and is {@code length} characters long. */
        int column(int start, int length) {
            int before = 0;
            for (int shorter = 1; shorter < length; shorter++) {
                before += n - shorter + 1; // the number of pieces that are `shorter` long
            }
            return before + start;
        }

        /** Fill the table and report whether the start symbol derives the whole sentence. */
        boolean parse() {
            for (int start = 0; start < n; start++) {
                char ch = words.get(start);
                for (Unary rule : unary) {
                    if (rule.terminal() == ch) {
                        derives.set(rule.head(), column(start, 1), 1);
                    }
                }
            }

            for (int length = 2; length <= n; length++) {
                for (int start = 0; start + length <= n; start++) {
                    int piece = column(start, length);
                    for (int split = 1; split < length; split++) { // the first `split` characters, then the rest
                        words.range("left", start, start + split - 1);
                        words.range("right", start + split, start + length - 1);
                        int first = column(start, split);
                        int rest = column(start + split, length - split);
                        for (Binary rule : binary) {
                            if (derives.value(rule.head(), piece) == 0 && derives.get(rule.left(), first) == 1
                                    && derives.get(rule.right(), rest) == 1) {
                                derives.set(rule.head(), piece, 1); // head -> left right fits this split
                            }
                        }
                    }
                }
            }
            words.range("left", 1, 0);
            words.range("right", 1, 0);

            int whole = column(0, n);
            if (derives.value(0, whole) == 0) {
                derives.mark(0, whole, "rejected");
                t.set("accepted", "no");
                return false;
            }
            t.set("accepted", "yes");
            TracedNodes tree = t.nodes("parse tree", "tree");
            grow(tree, tree.create(0, nonterminals.get(0)), 0, 0, n);
            return true;
        }

        /** Hang below {@code node} one way in which nonterminal {@code head} derives the piece, and mark the cells it uses. */
        private void grow(TracedNodes tree, TracedNode node, int head, int start, int length) {
            derives.mark(head, column(start, length), "path");
            if (length == 1) {
                node.setChildren(List.of(tree.create(0, String.valueOf(words.peek(start)))));
                return;
            }
            for (int split = 1; split < length; split++) {
                int first = column(start, split);
                int rest = column(start + split, length - split);
                for (Binary rule : binary) {
                    if (rule.head() == head && derives.value(rule.left(), first) == 1
                            && derives.value(rule.right(), rest) == 1) {
                        TracedNode leftNode = tree.create(0, nonterminals.get(rule.left()));
                        TracedNode rightNode = tree.create(0, nonterminals.get(rule.right()));
                        node.setChildren(List.of(leftNode, rightNode));
                        grow(tree, leftNode, rule.left(), start, split);
                        grow(tree, rightNode, rule.right(), start + split, length - split);
                        return;
                    }
                }
            }
        }
    }

    /** The grammar in one line, such as "S -> A B | B C; A -> a". */
    public static String describe(List<String> nonterminals, List<Binary> binary, List<Unary> unary) {
        List<String> lines = new ArrayList<>();
        for (int k = 0; k < nonterminals.size(); k++) {
            List<String> options = new ArrayList<>();
            for (Binary rule : binary) {
                if (rule.head() == k) {
                    options.add(nonterminals.get(rule.left()) + " " + nonterminals.get(rule.right()));
                }
            }
            for (Unary rule : unary) {
                if (rule.head() == k) {
                    options.add(String.valueOf(rule.terminal()));
                }
            }
            if (!options.isEmpty()) {
                lines.add(nonterminals.get(k) + " -> " + String.join(" | ", options));
            }
        }
        return String.join("; ", lines);
    }

    /**
     * Does the grammar derive the sentence? Rules come as names: ["S", "A", "B"] is S -> A B and
     * ["A", "a"] is A -> a. The sentence has at least one character.
     */
    public static boolean cyk(List<String> nonterminals, List<List<String>> binary, List<List<String>> unary,
            String sentence, Tracer t) {
        List<Binary> binaryRules = new ArrayList<>();
        for (List<String> rule : binary) {
            binaryRules.add(new Binary(nonterminals.indexOf(rule.get(0)), nonterminals.indexOf(rule.get(1)),
                    nonterminals.indexOf(rule.get(2))));
        }
        List<Unary> unaryRules = new ArrayList<>();
        for (List<String> rule : unary) {
            unaryRules.add(new Unary(nonterminals.indexOf(rule.get(0)), rule.get(1).charAt(0)));
        }
        t.note("Grammar: " + describe(nonterminals, binaryRules, unaryRules));
        return new Parser(t, nonterminals, binaryRules, unaryRules, sentence).parse();
    }

    private static List<String> strings(Json list) {
        List<String> out = new ArrayList<>();
        for (Json item : list.asList()) {
            out.add(item.asString());
        }
        return out;
    }

    private static List<List<String>> rules(Json list) {
        List<List<String>> out = new ArrayList<>();
        for (Json rule : list.asList()) {
            out.add(strings(rule));
        }
        return out;
    }

    public static void run(Json input, Tracer t) {
        cyk(strings(input.get("nonterminals")), rules(input.get("binary")), rules(input.get("unary")),
                input.get("sentence").asString(), t);
    }
}
