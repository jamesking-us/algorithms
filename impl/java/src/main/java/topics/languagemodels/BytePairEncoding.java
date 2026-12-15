// Byte-pair encoding: build a vocabulary by merging the most frequent pair of neighbouring symbols, over and over, then split new text with the same merges.
package topics.languagemodels;

import algoviz.Json;
import algoviz.TracedGrid;
import algoviz.TracedList;
import algoviz.Tracer;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class BytePairEncoding {
    private BytePairEncoding() {}

    private static final int LEFT = 0, RIGHT = 1, COUNT = 2; // the rows of the pair table: one column for each pair
    private static final int TOKEN = 0, FROM_LEFT = 1, FROM_RIGHT = 2; // the rows of the vocabulary: one column for each token id
    public static final int UNKNOWN = -1; // the id of a symbol the vocabulary does not have

    /** Two neighbouring symbols. */
    public record Pair(String left, String right) {}

    /** The pairs of a round, in the order they were first met, and how often each occurs. */
    public record PairCounts(List<Pair> pairs, List<Integer> totals) {}

    /** A table of short texts that rewrites only the cells whose content changes. */
    public static final class Sheet {
        final TracedGrid table;
        private final String[][] shown;

        public Sheet(TracedGrid table) {
            this.table = table;
            shown = new String[table.rows()][table.cols()];
            for (String[] row : shown) {
                Arrays.fill(row, "");
            }
        }

        public void write(int r, int c, String text) {
            if (shown[r][c].equals(text)) {
                return;
            }
            shown[r][c] = text;
            if (text.isEmpty()) {
                table.clear(r, c);
            } else {
                table.setText(r, c, text);
            }
        }

        /** Show `symbols` from the left of row `r` and empty the cells after them. */
        public void writeRow(int r, List<String> symbols) {
            for (int c = 0; c < table.cols(); c++) {
                write(r, c, c < symbols.size() ? symbols.get(c) : "");
            }
        }
    }

    /** The words of a text: the stretches between spaces. */
    public static List<String> splitWords(String text) {
        List<String> words = new ArrayList<>();
        for (String word : text.split(" ")) {
            if (!word.isEmpty()) {
                words.add(word);
            }
        }
        return words;
    }

    /** A word as its characters, each a symbol of its own. */
    public static List<String> characters(String word) {
        List<String> symbols = new ArrayList<>();
        for (int i = 0; i < word.length(); i++) {
            symbols.add(String.valueOf(word.charAt(i)));
        }
        return symbols;
    }

    /**
     * Every pair of neighbouring symbols and how often it occurs in the corpus, in the order the pairs are first met.
     *
     * <p>A word that occurs `counts[w]` times adds that much for each place the pair occurs in it.
     */
    public static PairCounts countPairs(List<List<String>> words, List<Integer> counts) {
        List<Pair> pairs = new ArrayList<>();
        List<Integer> totals = new ArrayList<>();
        for (int w = 0; w < words.size(); w++) {
            List<String> symbols = words.get(w);
            for (int i = 0; i + 1 < symbols.size(); i++) {
                Pair pair = new Pair(symbols.get(i), symbols.get(i + 1));
                if (!pairs.contains(pair)) {
                    pairs.add(pair);
                    totals.add(0);
                }
                int at = pairs.indexOf(pair);
                totals.set(at, totals.get(at) + counts.get(w));
            }
        }
        return new PairCounts(pairs, totals);
    }

    /** Replace each `left` followed by `right` with the one symbol `left + right`, scanning from the left. */
    public static List<String> merge(List<String> symbols, String left, String right) {
        List<String> merged = new ArrayList<>();
        int i = 0;
        while (i < symbols.size()) {
            if (i + 1 < symbols.size() && symbols.get(i).equals(left) && symbols.get(i + 1).equals(right)) {
                merged.add(left + right);
                i += 2;
            } else {
                merged.add(symbols.get(i));
                i += 1;
            }
        }
        return merged;
    }

    /**
     * Merge the most frequent pair, at most `limit` times. Returns the merges in the order they were made.
     *
     * <p>`words` holds each distinct word as its list of symbols and is rewritten in place; every merge
     * adds its new symbol to `tokens`, so a token's id is its place in that list.
     */
    public static List<Pair> train(List<List<String>> words, List<Integer> counts, int limit, List<String> tokens,
            Sheet wordSheet, Sheet pairSheet, TracedGrid vocabulary, Tracer t) {
        List<Pair> merges = new ArrayList<>();
        while (merges.size() < limit) {
            PairCounts counted = countPairs(words, counts);
            List<Pair> pairs = counted.pairs();
            List<Integer> totals = counted.totals();
            for (int k = 0; k < pairSheet.table.cols(); k++) {
                pairSheet.write(LEFT, k, k < pairs.size() ? pairs.get(k).left() : "");
                pairSheet.write(RIGHT, k, k < pairs.size() ? pairs.get(k).right() : "");
                pairSheet.write(COUNT, k, k < pairs.size() ? String.valueOf(totals.get(k)) : "");
            }
            if (pairs.isEmpty()) {
                t.note("Every word is one token: there is no pair left to merge");
                break;
            }
            int best = 0; // the most frequent pair; of several equally frequent, the one met first
            for (int k = 1; k < pairs.size(); k++) {
                if (totals.get(k) > totals.get(best)) {
                    best = k;
                }
            }
            String left = pairs.get(best).left();
            String right = pairs.get(best).right();
            pairSheet.table.mark(COUNT, best, "pivot");
            merges.add(new Pair(left, right));
            t.set("merges", merges.size());
            int token = tokens.size();
            tokens.add(left + right);
            vocabulary.setText(TOKEN, token, left + right);
            vocabulary.setText(FROM_LEFT, token, left);
            vocabulary.setText(FROM_RIGHT, token, right);
            for (int w = 0; w < words.size(); w++) {
                words.set(w, merge(words.get(w), left, right));
                wordSheet.writeRow(w, words.get(w));
            }
            pairSheet.table.mark(COUNT, best, "idle");
        }
        return merges;
    }

    /**
     * Split each word into characters, then apply the merges in the order they were learned. Returns the token ids.
     *
     * <p>`base` is the number of single characters in the vocabulary, so merge m made token `base + m`.
     */
    public static List<Integer> encode(List<String> text, List<Pair> merges, List<String> tokens, int base, Sheet sheet,
            TracedGrid vocabulary, TracedList ids, Tracer t) {
        List<List<String>> words = new ArrayList<>();
        for (String word : text) {
            words.add(characters(word));
        }
        for (int w = 0; w < words.size(); w++) {
            sheet.writeRow(w, words.get(w));
        }
        for (int m = 0; m < merges.size(); m++) {
            String left = merges.get(m).left();
            String right = merges.get(m).right();
            vocabulary.mark(TOKEN, base + m, "active");
            boolean used = false;
            for (int w = 0; w < words.size(); w++) {
                List<String> merged = merge(words.get(w), left, right);
                if (merged.size() < words.get(w).size()) {
                    used = true;
                    words.set(w, merged);
                    sheet.writeRow(w, merged);
                }
            }
            vocabulary.mark(TOKEN, base + m, used ? "visited" : "idle");
        }
        List<Integer> encoded = new ArrayList<>();
        for (int w = 0; w < words.size(); w++) {
            for (int c = 0; c < words.get(w).size(); c++) {
                int token = tokens.indexOf(words.get(w).get(c)); // -1, which is UNKNOWN, if it is not there
                if (token == UNKNOWN) {
                    sheet.table.mark(w, c, "rejected"); // a character the training text never had
                }
                ids.append(token);
                encoded.add(token);
            }
            t.note(text.get(w) + " = " + String.join(" + ", words.get(w)));
        }
        return encoded;
    }

    /** The labels first, first + 1, ... for the columns of a table. */
    private static List<String> numbered(int count, int first) {
        List<String> labels = new ArrayList<>();
        for (int k = 0; k < count; k++) {
            labels.add(String.valueOf(k + first));
        }
        return labels;
    }

    public static void run(Json input, Tracer t) {
        t.legend("pivot", "Most frequent pair");
        t.legend("active", "Merge being applied");
        t.legend("visited", "Merge used");
        t.legend("rejected", "Not in the vocabulary");
        // The corpus as its distinct words, each with the number of times it occurs.
        List<String> distinct = new ArrayList<>();
        List<Integer> counts = new ArrayList<>();
        for (String word : splitWords(input.get("corpus").asString())) {
            if (!distinct.contains(word)) {
                distinct.add(word);
                counts.add(0);
            }
            int at = distinct.indexOf(word);
            counts.set(at, counts.get(at) + 1);
        }
        List<List<String>> words = new ArrayList<>();
        for (String word : distinct) {
            words.add(characters(word));
        }
        int limit = input.get("merges").asInt();

        // The vocabulary starts as the single characters, in the order they first appear.
        List<String> tokens = new ArrayList<>();
        for (List<String> symbols : words) {
            for (String ch : symbols) {
                if (!tokens.contains(ch)) {
                    tokens.add(ch);
                }
            }
        }
        int base = tokens.size();

        int longest = 0;
        int places = 0; // the number of neighbouring pairs in the corpus: no round can have more different pairs
        List<String> labels = new ArrayList<>();
        for (int w = 0; w < distinct.size(); w++) {
            longest = Math.max(longest, distinct.get(w).length());
            places += distinct.get(w).length() - 1;
            labels.add(distinct.get(w) + " x" + counts.get(w));
        }
        TracedGrid wordTable = t.table("words", labels, numbered(longest, 1));
        TracedGrid pairTable = t.table("pair counts", List.of("left", "right", "count"), numbered(Math.max(1, places), 1));
        TracedGrid vocabulary = t.table("vocabulary", List.of("token", "left", "right"), numbered(base + limit, 0));
        Sheet wordSheet = new Sheet(wordTable);
        for (int w = 0; w < words.size(); w++) {
            wordSheet.writeRow(w, words.get(w));
        }
        for (int k = 0; k < base; k++) {
            vocabulary.setText(TOKEN, k, tokens.get(k));
        }
        List<Pair> merges = train(words, counts, limit, tokens, wordSheet, new Sheet(pairTable), vocabulary, t);
        t.note("Training is over: " + base + " characters and " + merges.size() + " merges make " + tokens.size() + " tokens");

        List<String> text = splitWords(input.get("encode").asString());
        if (text.isEmpty()) {
            return;
        }
        int widest = 0;
        for (String word : text) {
            widest = Math.max(widest, word.length());
        }
        TracedGrid encoding = t.table("encoding", text, numbered(widest, 1));
        TracedList ids = t.list("token ids");
        encode(text, merges, tokens, base, new Sheet(encoding), vocabulary, ids, t);
    }
}
